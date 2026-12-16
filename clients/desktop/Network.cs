using System;
using System.Drawing;
using System.Windows.Forms;
using System.IO;
using System.Reflection;
using System.Text;

partial class Dashboard {
    Panel netPage;
    Button viaWifi,github,clientTest,monitorTab,networkTab,airOn,airOff,ipCheck,wifiCheck,tcpTest,udpTest,remoteInstall,uplinkButton;
    Label routeMode,routeInfo,packets,apInfo,remoteInfo,progressLabel,ipSummary;
    ProgressBar uploadBar;
    TextBox journal;
    bool routing,probing,installing,hasUplink;
    string lastRover="",lastFailure="";
    DateTime probeStart,routePending;
    Panel Group(Panel parent,int x,int y,int w,int h){
        var p=new Panel{BackColor=Style.panel};
        p.SetBounds(x,y,w,h);parent.Controls.Add(p);return p;
    }
    void SelectPage(bool network){
        foreach(Control c in Controls)if(c!=netPage && c.Top-AutoScrollPosition.Y>=158)c.Visible=!network;
        netPage.Visible=network;
        if(network)netPage.BringToFront();
        monitorTab.BackColor=network?Style.field:Style.ink;
        monitorTab.ForeColor=network?Style.ink:Style.bg;
        networkTab.BackColor=network?Style.ink:Style.field;
        networkTab.ForeColor=network?Style.bg:Style.ink;
        if(network&&ready&&!probing)Send("status");
        NetworkControls();
    }
    void NetworkPage(){
        monitorTab=B(this,"Monitor",175,14,85,()=>SelectPage(false),true);
        networkTab=B(this,"Tunnel + OTA",267,14,118,()=>SelectPage(true));
        netPage=new Panel{BackColor=Style.bg,Visible=false};
        netPage.SetBounds(18,158,1064,528);Controls.Add(netPage);
        var p=Group(netPage,0,0,609,233);
        L(p,"IPv4 tunnel",18,12,202,30,19,Style.ink,true);
        routeMode=L(p,"Offline",226,13,363,27,14,Style.dim,true);
        routeMode.TextAlign=ContentAlignment.MiddleRight;
        routeInfo=L(p,"",18,47,570,40,14,Style.dim);
        packets=L(p,"",18,91,570,24,15,Style.blue,true);
        apInfo=L(p,"",18,119,576,24,13,Style.dim);
        airOn=B(p,"Start tunnel",18,169,171,()=>ChangeRoute(true),true);
        airOff=B(p,"Stop tunnel",199,169,170,()=>ChangeRoute(false));
        uplinkButton=B(p,"Wi-Fi uplink",379,169,209,NetworkSettings);
        var q=Group(netPage,621,0,444,233);
        L(q,"Remote checks",18,12,395,30,19,Style.ink,true);
        ipSummary=L(q,"",18,44,407,48,14,Style.dim);
        wifiCheck=B(q,"Direct Wi-Fi",18,99,197,()=>Probe("wifi"));
        ipCheck=B(q,"Tunnel HTTPS",226,99,199,()=>Probe("web"));
        tcpTest=B(q,"TCP echo",18,141,197,()=>Probe("tcp"));
        udpTest=B(q,"UDP echo",226,141,199,()=>Probe("udp"));
        clientTest=B(q,"Check delivery to a Wi-Fi client",18,183,407,()=>Probe("client"));
        var l=Group(netPage,0,246,609,264);
        L(l,"Network log",18,10,270,32,18,Style.ink,true);
        B(l,"RTK + IP tunnel",298,11,181,Corrections);
        B(l,"Clear",496,11,93,()=>journal.Clear());
        journal=new TextBox{Multiline=true,WordWrap=true,ReadOnly=true,ScrollBars=ScrollBars.Vertical,BackColor=Style.bg,
              ForeColor=Style.ink,Font=new Font("Consolas",13,GraphicsUnit.Pixel),BorderStyle=BorderStyle.None};
        journal.SetBounds(18,54,571,191);l.Controls.Add(journal);
        var f=Group(netPage,621,246,444,264);
        L(f,"Rover firmware",18,10,258,32,18,Style.ink,true);
        remoteInfo=L(f,"",18,43,403,27,14,Style.blue,true);
        L(f,"Copy the base firmware over the link (v6.32 pair) or the rover hotspot. Export walks first. To get a new build, open GitHub updates.",18,73,406,68,13,Style.dim);
        uploadBar=new ProgressBar();uploadBar.SetBounds(18,147,407,9);f.Controls.Add(uploadBar);
        progressLabel=L(f,"",18,162,406,42,13,Style.dim);
        remoteInstall=B(f,"ESP-NOW…",18,211,128,()=>Install(false),true);
        viaWifi=B(f,"Hotspot…",153,211,114,()=>Install(true));
        github=B(f,"GitHub updates",274,211,151,()=>{
            try{System.Diagnostics.Process.Start("https://wjcloudy.github.io/espnow-rtk-link/#update");}
            catch{Journal("Open https://wjcloudy.github.io/espnow-rtk-link/#update in Chrome or Edge.");}
        });
        NetworkControls();
    }
    void NetworkControls(){
        if(netPage==null)return;
        bool current=Num(lastStatus,"rev")>=608,enc=Field(lastStatus,"enc")=="on";
        bool idle=ready&&!testing&&!recording&&!probing&&DateTime.Now>=routePending;
        bool use=idle&&enc;
        bool direct=!DirectWifi&&use&&current&&!routing&&!hasUplink&&ap=="1";
        bool managed=Num(lastStatus,"rev")>=628&&Field(lastStatus,"RANGEPAIR_BOARD")=="s3-n16r8";
        bool saved=managed&&(((int)Num(lastStatus,"routeflags")&1)!=0);
        airOn.Text=managed?(saved?"Resume tunnel":"Save On"):"Start tunnel";
        airOff.Text=managed?(saved&&routing?"Pause or disable…":"Save Off"):"Stop tunnel";
        airOn.Enabled=use&&(!routing||(managed&&!saved))&&Num(lastStatus,"build")>=6&&(ap=="1"||(current&&ap=="0"));
        airOff.Enabled=idle&&(routing||saved);
        uplinkButton.Enabled=use&&current;
        ipCheck.Enabled=tcpTest.Enabled=udpTest.Enabled=use&&current&&routing;
        bool matching=Num(lastStatus,"rev")==632&&Field(lastStatus,"RANGEPAIR_BOARD")=="@APP_TARGET@";
        wifiCheck.Enabled=direct;viaWifi.Enabled=direct&&matching;remoteInstall.Enabled=use&&!routing&&matching;
        clientTest.Enabled=!DirectWifi&&ipCheck.Enabled&&ap=="1"&&!hasUplink&&Num(lastStatus,"netver")>=3;
        foreach(Button b in new[]{airOn,airOff,remoteInstall}){
            b.BackColor=b.Enabled?Style.mint:Style.field;
            b.ForeColor=b.Enabled?Style.bg:Style.dim;
        }
        networkTab.Text=routing?"Tunnel   ●   On":"Tunnel + OTA";
        routeMode.Text=!ready?"Disconnected":DateTime.Now<routePending?"Switching…":routing?"Active  /  ESP-NOW":"Off";
        if(managed&&ready&&DateTime.Now>=routePending)routeMode.Text=(routing?"Active":(((int)Num(lastStatus,"routeflags")&2)!=0?"Paused":"Idle"))+(saved?"   /   Saved On":"   /   Saved Off");
        routeMode.ForeColor=routing?Style.mint:Style.dim;
        routeInfo.Text=!ready?"Connect the paired base by USB.":!current?"Install v6.32 on the base to run checks and update the rover.":!enc?"Enable ESP-NOW encryption on the Monitor page.":routing?"Base   192.168.5.1    ↔    Rover   192.168.4.1":ap=="0"?"The rover needs USB Ethernet or its Wi-Fi hotspot to start the tunnel.":"Start the tunnel to route between both local networks. Direct Wi-Fi checks work with the tunnel off.";
        apInfo.Text=!ready?"":("Rover hotspot   "+(ap=="1"?"On    /    "+clientCount+" connected":ap=="0"?"Off":"Waiting for reply")+"       Base Wi-Fi   "+(hasUplink?"Connected":"Off"));
        ipSummary.Text=!ready?"Use the USB base to check both paths.":probing?"Check running. Watch the network log.":routing?"TCP and UDP run for 5 seconds. The client check sends packets through the rover and back over Wi-Fi.":"Check the rover hotspot directly from the base. The PC needs only USB.";
        remoteInfo.Text="Base  "+(!ready?"—":current?Revision(Num(lastStatus,"rev")):"Earlier build")+"      /      Rover  "+(lastRover==""?"Check to identify":lastRover);
        if(!probing&&!progressLabel.Text.StartsWith("Verified")&&!progressLabel.Text.StartsWith("Update unconfirmed"))progressLabel.Text=routing?"Stop the tunnel to enable firmware updates.":!remoteInstall.Enabled?"Use a matching @APP_TARGET@ build or choose GitHub updates.":DirectWifi?"Ready to send over direct Wi-Fi.":"Ready to send over ESP-NOW. No hotspot needed.";
        connect.Enabled=!installing;
    }
    void Journal(string s){
        if(journal.TextLength>16000)journal.Text=journal.Text.Substring(journal.TextLength-10000);
        journal.AppendText(DateTime.Now.ToString("HH:mm:ss")+"   "+s+"\r\n");
    }
    void ChangeRoute(bool on){
        bool managed=Num(lastStatus,"rev")>=628&&Field(lastStatus,"RANGEPAIR_BOARD")=="s3-n16r8";
        bool saved=managed&&(((int)Num(lastStatus,"routeflags")&1)!=0);
        string action=managed?(on?(saved?"resume":"enable"):"disable"):(on?"on":"off");
        if(!on&&saved&&routing){
            var reply=MessageBox.Show(this,"Pause for a test or update?\n\nYes   Pause for up to five minutes.\nNo    Change the saved setting to Off.\nCancel   Keep routing.","IP tunnel",MessageBoxButtons.YesNoCancel,MessageBoxIcon.Question,MessageBoxDefaultButton.Button3);
            if(reply==DialogResult.Cancel)return;
            if(reply==DialogResult.Yes)action="pause";
        }
        if(action!="pause"&&MessageBox.Show(this,on?(managed?"Start routing and keep it on after restarts? Saved port forwards will be active.":"Start routing between both local networks?"):(managed?"Save Off? Forwarded connections will close and the tunnel will stay off after restart.":"Stop the tunnel and disconnect remote clients?"),"IP tunnel",MessageBoxButtons.OKCancel,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.OK)return;
        routePending=DateTime.Now.AddSeconds(4);
        Journal(on?"Requesting tunnel…":"Stopping tunnel…");
        Send("tunnel "+action);Send("status");NetworkControls();
    }
    void Probe(string what){
        if(!ready||probing||testing||recording||!usb.IsOpen)return;
        probing=true;lastFailure="";probeStart=DateTime.Now;
        ControlsState();Send("probe "+what);
    }
    void Install(bool hotspot){
        Button selected=hotspot?viaWifi:remoteInstall;
        if(!selected.Enabled)return;
        if(MessageBox.Show(this,"Send the base’s v6.32 firmware to the rover over "+(hotspot?"the rover hotspot":DirectWifi?"direct Wi-Fi":"ESP-NOW")+"? This restarts the rover and clears any unsaved walk from its memory. Keep both boards powered until verification finishes.","Remote update",MessageBoxButtons.OKCancel,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.OK||!selected.Enabled)return;
        using(var file=Assembly.GetExecutingAssembly().GetManifestResourceStream("RangePair.manifest")){
            if(file==null||file.Length!=108){Journal("No firmware image manifest. Update stopped.");return;}
            var bytes=new BinaryReader(file).ReadBytes(108);
            installing=true;uploadBar.Value=0;progressLabel.Text="Checking the rover and master image…";
            probing=true;lastFailure="";probeStart=DateTime.Now;ControlsState();
            Send((hotspot?"probe install ":"relay confirm ")+BitConverter.ToString(bytes).Replace("-","").ToLowerInvariant());
        }
    }
    static string Revision(double n){return ((int)n/100)+"."+((int)n%100);}
    void NetworkLine(string s){
        if(s.StartsWith("PING ")||s.StartsWith("MASTER ")){
            if(Field(s,"tunnel")!=""){
                bool changed=routing!=(Field(s,"tunnel")=="1");
                routing=Field(s,"tunnel")=="1";
                if(changed){routePending=DateTime.MinValue;Journal(routing?"Tunnel active":"Tunnel off");}
            }
            if(Field(s,"iptx")!="")packets.Text="Master IP     "+Field(s,"iptx")+" sent     "+Field(s,"iprx")+" received     "+Field(s,"ipdrop")+" dropped";
            if(Field(s,"uplink")!="")hasUplink=Field(s,"uplink")=="1";
            return;
        }
        if(s.StartsWith("TUNNEL ")){
            routing=s.StartsWith("TUNNEL active");routePending=DateTime.MinValue;
            if(!routing)hasUplink=false;
            Journal(s);ControlsState();return;
        }
        if(s.StartsWith("UPLINK ")||s.StartsWith("ERROR")||s.StartsWith("UPDATE ")){
            if(s.StartsWith("UPLINK ready"))hasUplink=true;
            else if(s.StartsWith("UPLINK "))hasUplink=false;
            Journal(s);return;
        }
        if(!s.StartsWith("PROBE "))return;
        if(Field(s,"start")!=""){probing=true;probeStart=DateTime.Now;lastFailure="";}
        if(Field(s,"progress")!=""){
            uploadBar.Value=Math.Min(100,(int)Num(s,"progress"));
            progressLabel.Text="Uploading   "+uploadBar.Value+"%";return;
        }
        if(Field(s,"rev")!="")lastRover=Revision(Num(s,"rev"));
        if(Field(s,"uploaded")!="")progressLabel.Text="Image verified. Waiting for the rover to restart…";
        if(Field(s,"installed")=="632"){lastRover="6.32";progressLabel.Text="Verified v6.32 after rover restart.";uploadBar.Value=100;}
        if(Field(s,"failed")!="")lastFailure=Field(s,"failed").Replace('_',' ');
        if(Field(s,"http")=="200")
            Journal("Rover HTTPS 200   /   "+Field(s,"ms")+" ms   /   v"+lastRover+"   /   RX "+Field(s,"rx")+"   TX "+Field(s,"tx")+"   Drops "+Field(s,"drop"));
        else if(Field(s,"echo")!="")
            Journal(Field(s,"echo")+"   "+Field(s,"kbps")+" kbps   /   "+Field(s,"bytes")+" bytes verified in "+Field(s,"ms")+" ms");
        else if(Field(s,"client")!="")Journal("Wi-Fi client   /   "+Field(s,"client")+" verified replies");
        else if(Field(s,"done")!="ok"||Field(s,"failed")!="")Journal(s.Substring(6).Replace('_',' '));
        if(Field(s,"done")!=""){
            if(installing&&Field(s,"done")!="ok")progressLabel.Text="Update unconfirmed. "+lastFailure;
            installing=probing=false;
        }
        ControlsState();
    }
}
