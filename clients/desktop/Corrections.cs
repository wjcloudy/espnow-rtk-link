using System;
using System.Drawing;
using System.Windows.Forms;
using System.Text.RegularExpressions;

partial class Dashboard {
    Action<string> correctionsUpdate;
    void Corrections(){
        using(var window=new Form())
        using(var poll=new Timer{Interval=1200}){
            window.Text="RangePair   /   RTK + IP tunnel";
            window.BackColor=Style.bg;window.ClientSize=new Size(772,475);
            window.StartPosition=FormStartPosition.CenterParent;
            window.FormBorderStyle=FormBorderStyle.FixedDialog;window.MaximizeBox=false;
            L(window,"RTK + IP tunnel",20,10,300,38,22,Style.ink,true);
            window.ClientSize=new Size(772,590);
            var route=B(window,"Start IP tunnel",20,405,230,()=>ChangeRoute(!routing));
            var routeHelp=L(window,"Checking tunnel…",265,404,488,40,14,Style.dim);
            route.Enabled=false;
            var wan=L(window,"Waiting for uplink",20,526,352,40,14,Style.dim);
            B(window,"GPS receiver & pins",384,530,190,Receiver);
            B(window,"Base Wi-Fi",590,530,162,NetworkSettings);
            var state=L(window,"Waiting for USB master",320,12,430,34,15,Style.mint,true);
            state.TextAlign=ContentAlignment.MiddleRight;
            var left=L(window,"Base",20,58,222,183,14,Style.ink);
            var right=L(window,"Rover",528,58,224,183,14,Style.ink);
            var path=L(window,"",245,58,280,183,15,Style.blue,true);
            foreach(var box in new[]{left,right,path}){
                box.TextAlign=ContentAlignment.MiddleCenter;box.BackColor=Style.panel;
            }
            var stats=L(window,"",20,248,732,30,14,Style.dim);
            var speeds=new[]{"Off","9600","19200","38400","57600","115200","230400","460800","500000","921600","1000000"};
            L(window,"Base input",20,290,138,25,14,Style.dim);
            L(window,"Rover output",184,290,138,25,14,Style.dim);
            L(window,"IP limit · kbit/s",344,290,142,25,14,Style.dim);
            var a=C(window,speeds,20,320,146);
            var b=C(window,speeds,184,320,145);b.Items.RemoveAt(0);b.SelectedItem="115200";
            var limit=N(window,0,2000,0,1,344,320,136);
            var note=L(window,"0 leaves IP uncapped. Choose TCP only or USB injection on the rover dashboard.",20,356,732,34,14,Style.dim);
            var save=B(window,"Save on both boards",499,317,253,()=>{
                string rx=a.SelectedIndex==0?"0":a.Text;
                Send("rtk set "+rx+" "+limit.Value+" "+(rx=="0"?"0":b.Text));
                note.Text="Waiting for both radios to confirm…";
            },true);
            var test=B(window,"Send 20 test frames",20,464,230,()=>Send("rtk test 20"));
            L(window,"Tests require RTCM off. Synthetic frames never reach the GPS.",265,458,488,32,14,Style.dim);
            route.Enabled=save.Enabled=test.Enabled=false;
            bool init=false;
            DateTime seen=DateTime.MinValue;
            correctionsUpdate=s=>{
                Func<string,string> v=k=>Regex.Match(s,"\""+k+"\":\\s*\"?([a-z0-9-]+)").Groups[1].Value;
                if(v("roverBaud")=="")return;
                seen=DateTime.Now;
                wan.Text=WifiSummary(s);
                route.Text=routing?"Stop IP tunnel":"Start IP tunnel";
                route.Enabled=routing?airOff.Enabled:airOn.Enabled;
                routeHelp.Text=DateTime.Now<routePending?"Waiting for the pair…":
                    v("enc")!="1"?"Enable encryption to use the tunnel.":
                    routing?"Tunnel on. Stop it here without turning off corrections.":"Use IP traffic alongside RTK. Corrections have priority.";
                bool linked=v("paired")=="1",sync=v("sync")=="1",off=v("baud")=="0";
                if(!init){
                    a.SelectedItem=off?"Off":v("baud");if(!off)b.SelectedItem=v("roverBaud");
                    limit.Value=Int32.Parse(v("limit"));init=true;
                }
                state.Text=!linked?"No rover telemetry":!sync?"Synchronising":off?"RTCM off":v("input")=="0"?"Waiting for RTCM":"Base input age   "+v("age")+" ms";
                left.Text="BASE   /   USB console\n\nRX"+v("baseRx")+"   "+(off?"off":v("baud")+" baud")+"\n"+v("input")+" valid frames\n\n192.168.5.1   "+(v("baseAP")=="1"?v("baseClients")+" clients":"off")+"\nEcho 5090   "+(v("baseIP")=="1"?"on":"off");
                right.Text=linked?"ROVER   /   "+(v("io")=="2"?"USB injection":"USB console")+"\n\nTX"+v("roverTx")+"   "+(off||v("io")=="0"?"off":v("roverBaud")+" baud")+"\n"+v("output")+" received\n"+(off?"":"UART "+v("uartFrames")+"   Lost "+v("uartDrop"))+"\n192.168.4.1   "+(v("roverAP")=="1"?v("roverClients")+" clients":"off")+"\nTCP 2101   "+(off||v("roverAP")=="0"?"off":v("tcp")=="1"?"connected":"listening"):"ROVER\nNo recent telemetry";
                if(v("wState")=="3")left.Text+="\nWi-Fi   "+WifiValue(s,"wIP")+"   "+v("wRSSI")+" dBm";
                path.Text=linked?"←    ESP-NOW   "+v("mode")+"   CH "+v("ch")+"    →\n"+v("baseRSSI")+" dBm     /     "+v("roverRSSI")+" dBm\n\nRTCM   "+v("outBps")+" B/s    →\n\n"+(v("baseIP")=="1"&&v("roverIP")=="1"?"←    IPv4 tunnel    →":"IPv4 tunnel off"):"ESP-NOW unavailable";
                stats.Text="Queue   "+v("queue")+" / "+(v("radioSlots")==""?"8":v("radioSlots"))+"       Invalid   "+v("bad")+"       Drops   "+v("drop")+"       Test frames   "+v("testIn")+" sent   /   "+(linked?v("testOut"):"—")+" received";
                save.Enabled=linked;test.Enabled=sync&&off&&v("left")=="0";
                if(note.Text.StartsWith("Waiting")&&sync&&v("baud")== (a.SelectedIndex==0?"0":a.Text)&&(off||v("roverBaud")==b.Text)&&v("limit")==limit.Value.ToString())
                    note.Text="Both boards confirmed the settings.";
            };
            poll.Tick+=(o,e)=>{
                if(!usb.IsOpen||(DateTime.Now-seen).TotalSeconds>4){
                    wan.Text="Waiting for uplink";state.Text="Waiting for USB master";left.Text="Base";right.Text="Rover";path.Text=stats.Text="";
                    route.Enabled=save.Enabled=test.Enabled=false;
                }
                if(ready&&!probing&&!testing&&wifiUpdate==null)Send("rtk");
            };
            try{poll.Start();Send("rtk");window.ShowDialog(this);}
            finally{poll.Stop();correctionsUpdate=null;}
        }
    }
}
