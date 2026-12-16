using System;
using System.Text;
using System.Text.RegularExpressions;
using System.Drawing;
using System.Windows.Forms;

partial class Dashboard {
    Action<string> wifiUpdate;
    static string WifiValue(string s,string key){
        return Regex.Match(s,"\""+key+"\":\\s*\"?([a-z0-9.-]+)").Groups[1].Value;
    }
    static string WifiDecode(string value){
        var bytes=new byte[value.Length/2];
        for(int i=0;i<bytes.Length;i++)bytes[i]=Convert.ToByte(value.Substring(i*2,2),16);
        return Encoding.UTF8.GetString(bytes);
    }
    static string WifiEncode(string value){
        return BitConverter.ToString(Encoding.UTF8.GetBytes(value)).Replace("-","");
    }
    static string WifiSummary(string s){
        if(WifiValue(s,"wan")!="1")return "Waiting for base Wi-Fi telemetry";
        string[] names={"Off","Searching","Joining","Connected","Paused","Retry scheduled"};
        int n;
        if(!Int32.TryParse(WifiValue(s,"wState"),out n)||n<0||n>=names.Length)return "Unknown";
        string ssid=WifiDecode(WifiValue(s,"wName"));
        string summary=names[n]+(ssid==""?"":"   /   "+ssid);
        if(n==3)return summary+"   /   "+WifiValue(s,"wIP")+"   /   "+WifiValue(s,"wRSSI")+" dBm   /   "+(WifiValue(s,"wShare")=="1"?"Shared":"Base only");
        return summary+(WifiValue(s,"wAuto")=="1"?"   /   Auto reconnect":"");
    }
    class NetworkChoice{
        public int channel;
        public string ssid;
        public bool personal;
        public int rssi;
        public override string ToString(){
            return ssid+"      CH "+channel+"     "+rssi+" dBm"+(personal?"":"     unsupported");
        }
    }
    void ForwardSettings(Form owner,Func<string> read,Action<string> issue){
        using(var d=new Form())
        using(var t=new Timer{Interval=400}){
            d.Text="RangePair   /   Port forwarding";
            d.ClientSize=new Size(598,455);d.StartPosition=FormStartPosition.CenterParent;
            d.FormBorderStyle=FormBorderStyle.FixedDialog;d.BackColor=Style.bg;d.MaximizeBox=d.MinimizeBox=false;
            L(d,"Home network to rover",20,12,540,32,20,Style.ink,true);
            var list=L(d,"Reading base…",20,48,558,110,14,Style.mint);
            L(d,"Rule",20,173,70,22,14,Style.dim);
            L(d,"Protocol",99,173,92,22,14,Style.dim);
            L(d,"Base port",201,173,95,22,14,Style.dim);
            L(d,"Rover device IP",306,173,164,22,14,Style.dim);
            L(d,"Device port",478,173,118,22,14,Style.dim);
            var slot=C(d,new[]{"1","2","3","4"},20,200,68);
            var proto=C(d,new[]{"TCP","UDP"},99,200,90);
            var port=N(d,1024,49151,8080,1,201,200,93);
            L(d,"192.168.4.",306,199,86,27,15,Style.ink);
            var host=N(d,1,253,20,1,389,200,75);
            var dest=N(d,1,65535,80,1,478,200,98);
            L(d,"Use a stable rover address. Anyone on the base’s home subnet can reach an active service. Changing the saved network removes these rules.",20,238,550,57,14,Style.dim);
            var note=L(d,"",20,301,554,63,14,Style.blue);
            string key="",pending="";int waiting=0;DateTime until=DateTime.MinValue;
            Action<bool> apply=remove=>{
                int i=slot.SelectedIndex+1;
                if(!remove&&(port.Value==5090||(host.Value==1&&(proto.SelectedIndex!=0||dest.Value!=443)))){
                    note.Text="5090 is reserved. The rover board itself accepts only TCP 443.";return;
                }
                string data=remove?"0 0 0 0":(proto.SelectedIndex==0?"6":"17")+" "+port.Value+" "+host.Value+" "+dest.Value;
                string text=remove?"Remove rule "+i+"?":"Allow "+proto.Text+" "+port.Value+" → 192.168.4."+host.Value+":"+dest.Value+" from the home subnet when sharing starts?";
                if(MessageBox.Show(d,text,"Confirm forwarding",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                issue("forward "+i+" "+data);waiting=i-1;pending="["+data.Replace(" ",",")+"]";until=DateTime.Now.AddSeconds(12);
            };
            var save=B(d,"Save rule",20,378,177,()=>apply(false),true);
            var clear=B(d,"Remove rule",210,378,177,()=>apply(true));
            B(d,"Close",400,378,176,()=>d.Close());
            Action refresh=()=>{
                string s=read();
                string raw=Regex.Match(s,"\"pf\":\\[(.*?)\\],\"setup\"").Groups[1].Value;
                var rows=Regex.Matches(raw,@"\[(\d+),(\d+),(\d+),(\d+)\]");
                int mask;
                if(rows.Count!=4||!Int32.TryParse(WifiValue(s,"pfActive"),out mask)){
                    save.Enabled=clear.Enabled=false;list.Text="Waiting for a connected v6.17 base.";return;
                }
                int index=slot.SelectedIndex;
                var row=rows[index].Groups;
                bool empty=row[1].Value=="0";
                string current=index+rows[index].Value;
                if(key!=current){
                    key=current;proto.SelectedIndex=row[1].Value=="17"?1:0;
                    port.Value=empty?8080:Int32.Parse(row[2].Value);
                    host.Value=empty?20:Int32.Parse(row[3].Value);
                    dest.Value=empty?80:Int32.Parse(row[4].Value);
                }
                string ip=WifiValue(s,"wState")=="3"?WifiValue(s,"wIP"):"Base";
                string[] lines=new string[4];
                for(int j=0;j<4;j++){
                    var g=rows[j].Groups;
                    lines[j]=(j+1)+"    "+(g[1].Value=="0"?"Off":((mask&(1<<j))!=0?"Active":WifiValue(s,"wShare")=="1"?"Unavailable":"Saved")+"    "+(g[1].Value=="6"?"TCP":"UDP")+"    "+ip+":"+g[2].Value+"  →  192.168.4."+g[3].Value+":"+g[4].Value);
                }
                list.Text=String.Join("\n",lines);
                if(pending!=""){
                    if(rows[waiting].Value==pending){note.Text="Confirmed by the base.";pending="";}
                    else if(DateTime.Now>until){note.Text="Unconfirmed. Check for duplicate ports or destinations.";pending="";}
                    else note.Text="Waiting for confirmation…";
                }
                bool locked=routing||WifiValue(s,"tunnel")=="1"||WifiValue(s,"wSaved")!="1";
                if(locked)note.Text="Save Wi-Fi and stop the tunnel to edit rules.";
                else if(note.Text.StartsWith("Save Wi-Fi"))note.Text="";
                save.Enabled=!locked&&pending==""&&WifiValue(s,"wPending")=="0";
                clear.Enabled=save.Enabled&&!empty;
            };
            slot.SelectedIndexChanged+=(o,e)=>refresh();
            t.Tick+=(o,e)=>refresh();refresh();t.Start();d.ShowDialog(owner);
        }
    }
    void NetworkSettings(){
        using(var d=new Form())
        using(var t=new Timer{Interval=1050}){
            d.Text="RangePair   /   Wi-Fi uplink";
            d.ClientSize=new Size(610,549);d.StartPosition=FormStartPosition.CenterParent;
            d.FormBorderStyle=FormBorderStyle.FixedDialog;d.BackColor=Style.bg;d.MaximizeBox=d.MinimizeBox=false;
            L(d,"Base Wi-Fi uplink",20,14,350,32,20,Style.ink,true);
            var summary=L(d,"Reading the master…",20,50,570,43,14,Style.mint,true);
            var detail=L(d,"",20,95,570,42,14,Style.dim);
            var names=C(d,new string[0],20,148,392);
            var input=new TextBox{MaxLength=32};
            var key=new TextBox{MaxLength=63,UseSystemPasswordChar=true};
            foreach(TextBox x in new[]{input,key}){
                x.Font=Style.Font(15);x.ForeColor=Style.ink;x.BackColor=Style.field;
                x.BorderStyle=BorderStyle.FixedSingle;d.Controls.Add(x);
            }
            L(d,"Network name",20,187,250,25,14,Style.dim);
            L(d,"Password",311,187,250,25,14,Style.dim);
            input.SetBounds(20,216,273,30);key.SetBounds(311,216,276,30);
            var note=L(d,"Use the same 2.4 GHz channel on the access point and both radios.",20,253,570,45,14,Style.blue);
            int channel=0;bool auto=false,saved=false,online=false,busy=true;
            DateTime last=DateTime.MinValue,hold=DateTime.MinValue;
            string previous="",scanId="";
            bool awaitingScan=false;
            Action<string> issue=action=>{
                awaitingScan=action=="scan";hold=DateTime.Now.AddSeconds(awaitingScan?12:2);
                note.Text=awaitingScan?"Scanning at the base…":"Command sent. Check the connection status above.";
                Send("wifi "+action);
            };
            var scan=B(d,"Scan at base",422,146,165,()=>{
                if(MessageBox.Show(d,"Scanning briefly pauses ESP-NOW and corrections. Continue?","Wi-Fi scan",MessageBoxButtons.YesNo)==DialogResult.Yes)issue("scan");
            });
            var join=B(d,"Join and save",20,306,260,()=>{
                var selected=names.SelectedItem as NetworkChoice;
                if(selected!=null&&selected.ssid==input.Text&&(!selected.personal||selected.channel>11)){
                    note.Text="Select a personal Wi-Fi network on channels 1–11.";return;
                }
                string a=WifiEncode(input.Text),b=WifiEncode(key.Text);
                if(a.Length<2||a.Length>64||b.Length<16||b.Length>126){
                    note.Text="Network name must be 1–32 bytes. Password must be 8–63 bytes.";return;
                }
                if(saved&&MessageBox.Show(d,"Replace the saved network after connecting successfully?","Wi-Fi",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                int target=selected!=null&&selected.ssid==input.Text?selected.channel:channel;
                if(target!=channel&&MessageBox.Show(d,"Move both radios from channel "+channel+" to "+target+" and join? The rover hotspot restarts and corrections pause. The pair will follow future channel changes.","Move pair",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                issue("join "+target+" "+a+" "+b);key.Clear();
            },true);
            var move=B(d,"Move both radios",293,306,294,()=>{
                var row=names.SelectedItem as NetworkChoice;
                if(row==null||row.channel==channel||row.channel>11||auto||online)return;
                if(MessageBox.Show(d,"Move both boards to channel "+row.channel+" and save? The rover hotspot restarts.","Move pair",MessageBoxButtons.YesNo)==DialogResult.Yes){
                    Send("channel "+row.channel+" confirm");note.Text="Waiting for the pair to confirm the channel.";
                    hold=DateTime.Now.AddSeconds(4);
                }
            });
            var resume=B(d,"Reconnect",20,350,181,()=>issue("resume"));
            var pause=B(d,"Pause",213,350,181,()=>issue("pause"));
            var forget=B(d,"Forget",406,350,181,()=>{
                if(MessageBox.Show(d,"Remove the network, password and forwarding rules?","Forget Wi-Fi",MessageBoxButtons.YesNo)==DialogResult.Yes)issue("forget");
            });
            string forwardState="";
            L(d,"Pause keeps the profile. Avoid networks overlapping 192.168.4.x or 192.168.5.x.",20,394,338,77,14,Style.dim);
            B(d,"Port forwarding",377,410,210,()=>ForwardSettings(d,()=>ready&&(DateTime.Now-last).TotalSeconds<=4?forwardState:"",issue));
            var tunnel=B(d,"Start tunnel",20,494,275,()=>{d.Close();ChangeRoute(!routing);});
            B(d,"Close",309,494,278,()=>d.Close());
            Action controls=()=>{
                bool stale=(DateTime.Now-last).TotalSeconds>4||!ready;
                bool available=!stale&&!routing&&DateTime.Now>=hold&&Field(lastStatus,"enc")=="on";
                if(stale)summary.Text="Waiting for USB master v6.8";
                scan.Enabled=join.Enabled=names.Enabled=available&&!busy;
                resume.Enabled=available&&!busy&&saved&&!online;
                pause.Enabled=available&&(auto||busy);
                forget.Enabled=available&&saved;
                var row=names.SelectedItem as NetworkChoice;
                move.Enabled=available&&!busy&&!auto&&!online&&row!=null&&row.channel<=11&&row.channel!=channel;
                tunnel.Text=routing?"Stop tunnel":"Start tunnel";
                tunnel.Enabled=!stale&&!busy&&DateTime.Now>=hold;
            };
            names.SelectionChangeCommitted+=(o,e)=>{
                var item=names.SelectedItem as NetworkChoice;
                if(item==null)return;
                input.Text=item.ssid;key.Clear();
                note.Text=!item.personal?"Requires WPA personal Wi-Fi.":item.channel==channel?"Ready to join.":item.channel>11?"Outside channels 1–11.":"Joining will move both radios to channel "+item.channel+".";
                controls();
            };
            wifiUpdate=s=>{
                Func<string,string> v=k=>WifiValue(s,k);
                if(v("wan")!="1")return;
                last=DateTime.Now;forwardState=s;summary.Text=WifiSummary(s);
                channel=Int32.Parse(v("ch"));saved=v("wSaved")=="1";auto=v("wAuto")=="1";
                online=v("wState")=="3";hasUplink=online;
                busy=v("wPending")=="1"||v("wState")=="1"||v("wState")=="2";
                string[] reasons={"","Base busy","Not found on this channel","Check signal or password","Overlapping subnet","Storage error","Wrong channel","Request timed out","Unsupported security"};
                int error=Int32.Parse(v("wResult"));
                detail.Text="CH "+channel+"    /    "+(saved?"Profile saved":"No saved profile")+"    /    "+(routing?"Stop the tunnel to edit Wi-Fi":error>0&&error<reasons.Length?reasons[error]:auto?"Auto reconnect on":"Auto reconnect off");
                string list=Regex.Match(s,"\"wRows\":(.*)\\}$").Groups[1].Value;
                if(list!=previous){
                    previous=list;names.Items.Clear();
                    foreach(Match m in Regex.Matches(list,"\\[\"([0-9a-f]+)\",([0-9]+),(-?[0-9]+),([01])\\]")){
                        names.Items.Add(new NetworkChoice{ssid=WifiDecode(m.Groups[1].Value),channel=Int32.Parse(m.Groups[2].Value),rssi=Int32.Parse(m.Groups[3].Value),personal=m.Groups[4].Value=="1"});
                    }
                }
                if(awaitingScan&&scanId!=v("wScan")&&v("wPending")=="0"){
                    awaitingScan=false;hold=DateTime.MinValue;
                    note.Text=names.Items.Count+" networks found on the base.";
                }
                if(!awaitingScan)scanId=v("wScan");
                controls();
            };
            t.Tick+=(o,e)=>{
                if(awaitingScan&&DateTime.Now>=hold){awaitingScan=false;note.Text="Scan timed out. Try again.";}
                controls();if(ready&&!testing&&!probing)Send("rtk");
            };
            try{controls();t.Start();Send("rtk");d.ShowDialog(this);}
            finally{t.Stop();key.Clear();wifiUpdate=null;Send("status");}
        }
    }
}
