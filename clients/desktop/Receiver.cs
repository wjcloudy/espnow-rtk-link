using System;
using System.Linq;
using System.IO;
using System.Reflection;
using System.Drawing;
using System.Windows.Forms;
using System.Text.RegularExpressions;

partial class Dashboard {
    static string OutputPins(string profile){return profile=="3"?"0 1 3 4 5 6 7 10":profile=="2"?"1 2 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 21 38 39 40 41 42 47 48":"4 13 14 16 17 18 19 21 22 23 25 26 27 32 33";}
    Action<string> receiverUpdate;
    void Receiver(){
        using(var f=new Form())
        using(var reader=new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream("RangePair.receivers"))){
            var rows=reader.ReadToEnd().Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries).Select(x=>x.Split('\t')).ToArray();
            f.Text="RangePair   /   GPS receiver and pins";
            f.BackColor=Style.bg;f.ClientSize=new Size(648,570);
            f.StartPosition=FormStartPosition.CenterParent;f.FormBorderStyle=FormBorderStyle.FixedDialog;f.MaximizeBox=false;
            L(f,"GPS receiver",22,10,330,38,22,Style.ink,true);
            var end=C(f,new[]{"Base","Rover"},420,15,205);
            var info=L(f,"Waiting for board…",22,53,600,25,14,Style.mint);
            L(f,"Receiver model",22,85,300,24,14,Style.dim);
            L(f,"Current GPS baud rate",340,85,280,24,14,Style.dim);
            var model=C(f,new[]{"RTK1010","UM960 family"},22,112,290);
            var speed=C(f,new[]{"9600","19200","38400","57600","115200","230400","460800","500000","921600","1000000"},340,112,285);
            speed.SelectedItem="115200";
            var action=C(f,new string[0],22,159,603);
            var preview=L(f,"",22,196,600,28,16,Style.blue,true);
            string[] g=null;string key="",token="";DateTime sent=DateTime.MinValue,seen=sent;
            var result=L(f,"",22,488,600,75,14,Style.mint);
            bool wired=false;string pixel="0";
            var native=B(f,"USB Ethernet",265,437,360,()=>{
                if(g==null||token!=""||(DateTime.Now-seen).TotalSeconds>4)return;
                var mode=wired?"Wi-Fi and serial":"USB Ethernet and serial";
                if(MessageBox.Show(f,"Restart "+end.Text+" with "+mode+"? Save walks first. The local connection will drop.","Change USB mode",MessageBoxButtons.OKCancel,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.OK)return;
                token=g[0];sent=DateTime.Now;result.Text="Requesting USB change…";
                Send("gp "+end.SelectedIndex+" "+token+" "+(wired?"0":"1")+" 65535 0 0 0");
            });
            native.Visible=false;
            L(f,"Pin assignments",22,275,400,38,20,Style.ink,true);
            var pins=new ComboBox[3];
            for(int i=0;i<3;i++){
                L(f,new[]{"GPS input (RX)","GPS output (TX)","Status LED"}[i],22+i*206,320,185,24,14,Style.dim);
                pins[i]=C(f,new string[0],22+i*206,348,185);
            }
            L(f,"Cross RX and TX. Use 3.3 V serial and a shared ground. Stop corrections to edit pins.",22,380,603,47,14,Style.dim);
            Action<bool> submit=pin=>{
                if(g==null||token!=""||(DateTime.Now-seen).TotalSeconds>4)return;
                var values=pin?pins.Select(p=>p.Text).ToArray():g.Skip(3).Take(3).ToArray();
                if(values.Distinct().Count()!=3||(pixel!="0"&&values.Contains(pixel))){result.Text="Pick separate pins for GPS, PWM and RGB.";return;}
                int index=pin?0:Array.FindIndex(rows,row=>row[0]==model.Text&&row[1]==action.Text)+1;
                if(!pin&&index<1)return;
                var text=end.Text+"   RX "+values[0]+"   TX "+values[1]+"   LED "+values[2];
                if(MessageBox.Show(f,text+"\n\n"+(pin?"Save these pin assignments?":"Send to "+model.Text+" at "+speed.Text+" baud?\n"+preview.Text),"Confirm change",MessageBoxButtons.YesNo,MessageBoxIcon.Question)!=DialogResult.Yes)return;
                token=g[0];sent=DateTime.Now;result.Text="Waiting for confirmation…";
                Send("gp "+end.SelectedIndex+" "+token+" "+(pin?"0":speed.Text)+" "+index+" "+string.Join(" ",values));
            };
            var send=B(f,"Review and send",22,232,230,()=>submit(false),true);
            var save=B(f,"Save pins on this board",22,437,230,()=>submit(true),true);
            save.Enabled=send.Enabled=false;
            Action load=()=>{
                action.Items.Clear();
                action.Items.AddRange(rows.Where(r=>r[0]==model.Text).Select(r=>r[1]).ToArray());
                action.SelectedIndex=0;
            };
            model.SelectedIndexChanged+=(o,e)=>load();
            action.SelectedIndexChanged+=(o,e)=>{if(action.SelectedIndex>=0)preview.Text=rows.First(r=>r[0]==model.Text&&r[1]==action.Text)[2];};
            load();
            end.SelectedIndexChanged+=(o,e)=>{g=null;key="";native.Visible=false;result.Text="";save.Enabled=send.Enabled=false;Send("rtk");};
            receiverUpdate=s=>{
                var match=Regex.Match(s,"\"gps"+end.SelectedIndex+"\":\\[([0-9,]+),\"([^\"]*)\"\\]");
                if(!match.Success){info.Text="Update both boards to firmware 6.8.";save.Enabled=send.Enabled=false;return;}
                var a=match.Groups[1].Value.Split(',');if(a.Length!=7)return;
                g=a;seen=DateTime.Now;
                pixel=Regex.Match(s,"\"light"+end.SelectedIndex+"\":\\[\\d+,(\\d+),").Groups[1].Value;
                string side=end.SelectedIndex==0?"base":"rover";
                native.Visible=s.Contains("\""+side+"Native\":1");
                wired=Regex.IsMatch(s,"\""+side+"Usb\":[12]");
                native.Text=wired?"USB serial + Ethernet → Switch to Wi-Fi":"USB serial + Wi-Fi → Enable Ethernet";
                var b=Regex.Match(s,"\""+(end.SelectedIndex==0?"baud":"roverBaud")+"\":(\\d+)").Groups[1].Value;
                bool active=g[0]!="0"&&s.Contains("\"enc\":1")&&!s.Contains("\"io\":2");
                info.Text=active?end.Text+"   /   RX "+g[3]+"   TX "+g[4]+"   LED "+g[5]:"Check encryption, board connection and USB injection.";
                var next=string.Join("/",g.Skip(2).Take(4))+"/"+b;
                if(active&&key!=next){
                    key=next;
                    var list=OutputPins(g[2]);
                    for(int i=0;i<3;i++){
                        pins[i].Items.Clear();
                        pins[i].Items.AddRange((list+(i==0&&g[2]=="1"?" 34 35 36 39":i==2&&g[2]!="2"?" 2":"")).Split(' '));
                        pins[i].SelectedItem=g[i+3];
                    }
                    speed.Enabled=b=="0";if(!speed.Enabled)speed.SelectedItem=b;
                }
                if(token!=""){
                    bool expired=(seen-sent).TotalSeconds>7;
                    if(token==g[1]){
                        var msg=new[]{"Pending","Sent to UART. GPS acceptance unconfirmed.","Pins saved.","Board busy.","Check GPS baud and pin settings.","UART or storage error.","USB mode saved. Restarting."};
                        int n=int.Parse(g[6]);result.Text=(n<msg.Length?msg[n]:"Unknown result")+" "+match.Groups[2].Value;
                        if(n!=1||match.Groups[2].Length>0||expired)token="";
                    }else if(expired){result.Text="Unconfirmed. Check the receiver.";token="";}
                }
                end.Enabled=token=="";
                native.Enabled=active&&end.Enabled&&!s.Contains("\"tunnel\":1");
                send.Enabled=active&&end.Enabled;save.Enabled=send.Enabled&&b=="0";
            };
            try{Send("rtk");f.ShowDialog(this);}finally{receiverUpdate=null;}
        }
    }
}
