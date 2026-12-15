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
                if(MessageBox.Show(d,"Remove the network and password from the base?","Forget Wi-Fi",MessageBoxButtons.YesNo)==DialogResult.Yes)issue("forget");
            });
            L(d,"Join saves one profile on the base after a successful connection. Both radios follow channel changes automatically. Pause keeps the profile for later. Use a separate LAN from 192.168.4.x and 192.168.5.x.",20,392,568,77,14,Style.dim);
            var tunnel=B(d,"Start tunnel",20,494,275,()=>{d.Close();ChangeRoute(!routing);});
            B(d,"Close",309,494,278,()=>d.Close());
            Action controls=()=>{
                bool stale=(DateTime.Now-last).TotalSeconds>4||!ready;
                bool available=!stale&&!routing&&DateTime.Now>=hold&&Field(lastStatus,"enc")=="on";
                if(stale)summary.Text="Waiting for USB master v6.6";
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
                last=DateTime.Now;summary.Text=WifiSummary(s);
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
