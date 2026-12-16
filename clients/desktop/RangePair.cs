using System;
using System.IO;
using System.IO.Ports;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System.Reflection;

[assembly: AssemblyVersion("6.36.0.0")]
[assembly: AssemblyFileVersion("6.36.0.0")]
sealed class ConsoleButton:Button {
    bool over,pressed;
    public ConsoleButton(){DoubleBuffered=true;}
    protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);over=true;Invalidate();}
    protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);over=pressed=false;Invalidate();}
    protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);pressed=true;Invalidate();}
    protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);pressed=false;Invalidate();}
    protected override void OnPaint(PaintEventArgs e){
        Graphics g=e.Graphics;
        g.Clear(Parent==null?Style.panel:Parent.BackColor);
        g.SmoothingMode=SmoothingMode.AntiAlias;
        bool hot=BackColor==Style.ink;
        var fill=!Enabled?Style.field:pressed?FlatAppearance.MouseDownBackColor:over?FlatAppearance.MouseOverBackColor:BackColor;
        var line=Focused&&ShowFocusCues?Style.blue:hot&&Enabled?fill:Color.FromArgb(59,59,66);
        int d=Math.Min(18,Math.Min(Width,Height)-4);
        if(d<2)return;
        using(var path=new GraphicsPath())
        using(var brush=new SolidBrush(fill))
        using(var border=new Pen(line,Focused&&ShowFocusCues?2:1)){
            path.AddArc(1,1,d,d,180,90);path.AddArc(Width-d-2,1,d,d,270,90);
            path.AddArc(Width-d-2,Height-d-2,d,d,0,90);path.AddArc(1,Height-d-2,d,d,90,90);
            path.CloseFigure();g.FillPath(brush,path);g.DrawPath(border,path);
        }
        TextRenderer.DrawText(g,Text,Font,ClientRectangle,Enabled?ForeColor:Style.dim,
            TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
    }
}
static class Style {
    public static Color bg=Color.FromArgb(7,7,8), panel=Color.FromArgb(22,22,24),
        field=Color.FromArgb(34,34,38), ink=Color.FromArgb(243,243,245),
        dim=Color.FromArgb(173,173,185), mint=Color.FromArgb(61,220,145),
        blue=Color.FromArgb(114,179,255), amber=Color.FromArgb(255,191,101),
        red=Color.FromArgb(255,125,120);
    public static Font Font(int size,bool bold=false) {
        return new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
    }
}
class Sample {
    public int down, up;
    public bool ok, confirmed;
    public double rtt;
}
class Plot:Panel {
    public List<Sample> series=new List<Sample>();
    public Plot() { DoubleBuffered=true; BackColor=Style.panel; }
    public void Add(Sample s) { series.Add(s); if(series.Count>90) series.RemoveAt(0); Invalidate(); }
    protected override void OnPaint(PaintEventArgs e) {
        base.OnPaint(e);
        var g=e.Graphics; g.SmoothingMode=SmoothingMode.AntiAlias;
        float x0=48, dx=(Width-66)/89f, y0=10, dy=(Height-35)/100f;
        using(var font=Style.Font(11))
        using(var muted=new SolidBrush(Style.dim))
        using(var grid=new Pen(Style.field))
        using(var p1=new Pen(Style.mint,2))
        using(var p2=new Pen(Style.blue,2))
        using(var miss=new Pen(Style.red,3))
        using(var weak=new Pen(Style.amber,3)){
            for(int i=0;i<=100;i+=20) {
                float y=y0+i*dy;
                g.DrawString((-i).ToString(),font,muted,7,y-7);
                g.DrawLine(grid,x0,y,Width-14,y);
            }
            for(int i=0;i<=3;i++){
                float x=x0+i*dx*29.667f;
                g.DrawLine(grid,x,y0,x,y0+100*dy);
                g.DrawString(i==3?"Now":("-"+(90-i*30)),font,muted,x-11,Height-18);
            }
            Sample prev=null;
            for(int i=0;i<series.Count;i++) {
                Sample s=series[i]; float x=x0+dx*(90-series.Count+i);
                if(!s.ok || !s.confirmed) g.DrawLine(!s.ok?miss:weak,x,y0+100*dy-9,x,y0+100*dy);
                if(s.ok) {
                    if(prev!=null && prev.ok) {
                        g.DrawLine(p1,x-dx,y0-prev.down*dy,x,y0-s.down*dy);
                        g.DrawLine(p2,x-dx,y0-prev.up*dy,x,y0-s.up*dy);
                    }
                    g.DrawEllipse(p1,x-1,y0-s.down*dy-1,2,2);
                    g.DrawEllipse(p2,x-1,y0-s.up*dy-1,2,2);
                }
                prev=s;
            }
            if(series.Count==0) g.DrawString("Waiting for heartbeat samples",Font,muted,245,Height/2-18);
        }
    }
}
partial class Dashboard:Form {
    readonly SerialPort usb=new SerialPort();
    readonly Timer timer=new Timer{Interval=65};
    readonly string[] modes={"1m","6m","18m","lr500","lr250"}, powers={"low","normal","high","18"};
    readonly string[] names={"1 Mbps","6 Mbps","18 Mbps","Long range 500 kbps","Long range 250 kbps"};
    readonly List<string> events=new List<string>(), results=new List<string>();
    readonly List<Control> gated=new List<Control>();
    readonly Plot plot=new Plot();
    readonly string logRoot=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"RangePair");
    string buffer="",mode="",power="",original="",roverCap="",file="",tag="";
    string ap="",apSaved="",clientCount="";
    string lastStatus="",lightTest="",lastRate="";
    DateTime lastStatusTime;
    int sent=0, passed=0,confirmed=0,step=-1,interval=1000,burstSeconds=5;
    double sum=0;
    bool ready=false, testing=false, sweeping=false, stopping=false, recording=false, raw=false;
    DateTime lastLine, lastPing, start, testStart, deadline;
    ComboBox ports,rate,pwr;
    NumericUpDown delay, seconds, size, minutes;
    Label usbState,link,down,up,lat,quality,subtitle,rangeTime,rangeStats,notice,testState,radio,peerState;
    Button encryptionButton,channelButton,connect,run,all,stop,walk,view,scan;
    TextBox data, landmark;
    static readonly CultureInfo ci=CultureInfo.InvariantCulture;

    Panel Box(int x,int y,int w,int h) {
        Panel p=new Panel{BackColor=Style.panel};
        p.SetBounds(x,y,w,h);Controls.Add(p);return p;
    }
    Label L(Control p,string s,int x,int y,int w,int h,int n,Color color,bool bold=false) {
        var l=new Label{Text=s,Font=Style.Font(n,bold),ForeColor=color,TextAlign=ContentAlignment.MiddleLeft,AutoEllipsis=true};
        l.SetBounds(x,y,w,h);p.Controls.Add(l);return l;
    }
    Button B(Control p,string s,int x,int y,int w,Action a,bool hot=false) {
        var b=new ConsoleButton{Text=s,BackColor=hot?Style.ink:Style.field,ForeColor=hot?Style.bg:Style.ink,
            FlatStyle=FlatStyle.Flat,Cursor=Cursors.Hand,Font=Style.Font(13,true),UseVisualStyleBackColor=false};
        b.FlatAppearance.BorderSize=0;
        b.FlatAppearance.MouseOverBackColor=hot?Color.FromArgb(215,215,221):Color.FromArgb(57,59,67);
        b.FlatAppearance.MouseDownBackColor=hot?Style.mint:Color.FromArgb(70,73,84);
        b.SetBounds(x,y,w,32);b.Click+=(o,e)=>a();p.Controls.Add(b);return b;
    }
    ComboBox C(Control p,string[] options,int x,int y,int w) {
        var b=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList,FlatStyle=FlatStyle.Flat,
            Font=Style.Font(14),BackColor=Style.field,ForeColor=Style.ink};
        b.DrawMode=DrawMode.OwnerDrawFixed;
        b.ItemHeight=20;
        b.DrawItem+=(sender,e)=>{
            if(e.Index<0)return;
            bool selected=(e.State&DrawItemState.Selected)!=0 && (e.State&DrawItemState.ComboBoxEdit)==0;
            Color fill=selected?Style.ink:Style.field;
            using(var brush=new SolidBrush(fill))e.Graphics.FillRectangle(brush,e.Bounds);
            TextRenderer.DrawText(e.Graphics,b.GetItemText(b.Items[e.Index]),e.Font,e.Bounds,
                selected?Style.bg:b.Enabled?Style.ink:Style.dim,
                TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
            if(b.Focused)e.DrawFocusRectangle();
        };
        b.SetBounds(x,y,w,27);b.Items.AddRange(options);if(options.Length>0)b.SelectedIndex=0;
        p.Controls.Add(b);return b;
    }
    NumericUpDown N(Control p,int low,int high,int v,int inc,int x,int y,int w) {
        var b=new NumericUpDown{Font=Style.Font(15),BackColor=Style.field,ForeColor=Style.ink,BorderStyle=BorderStyle.FixedSingle,
            Minimum=low,Maximum=high,Value=v,Increment=inc};
        b.SetBounds(x,y,w,27);p.Controls.Add(b);return b;
    }
    Label Metric(int x,string title,Color c) {
        var p=Box(x,66,257,80);
        L(p,title,15,7,226,21,12,Style.dim,true);
        var number=L(p,"—",13,26,235,46,29,c,true);
        number.Font=new Font("Consolas",29,FontStyle.Bold,GraphicsUnit.Pixel);
        return number;
    }
    public Dashboard() {
        Text="RangePair 6.36  /  Radio field console";
        BackColor=Style.bg;ForeColor=Style.ink;Font=Style.Font(13);AutoScaleMode=AutoScaleMode.None;
        ClientSize=new Size(1100,686);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
        StartPosition=FormStartPosition.CenterScreen;
        AutoScroll=true;
        var bounds=Screen.PrimaryScreen.WorkingArea;
        ClientSize=new Size(Math.Min(1100,bounds.Width-22),Math.Min(686,bounds.Height-51));
        L(this,"RangePair",18,7,114,45,19,Style.ink,true);
        L(this,"v6.36",135,17,38,24,12,Style.dim,true);
        B(this,"Connection guide",508,14,136,()=>MessageBox.Show(this,
            "Use the base COM port for Windows control. The rover only needs power.\n\n"+
            ("@APP_TARGET@"=="s3-n16r8"?
            "USB / UART    CH343 serial for setup and recovery.\nUSB / OTG    Serial and optional Ethernet share this socket.\n\n":"")+
            "Rover dashboard    https://192.168.4.1 on its local network.\nBase dashboard    Use the base home IP with HTTPS when enabled.\n\n"+
            "The tunnel connects the networks. Radio controls, RTCM and pings work without it.",
            "Connect to RangePair",MessageBoxButtons.OK,MessageBoxIcon.Information));
        B(this,"Setup wizard",392,14,109,SetupWizard);
        usbState=L(this,"Disconnected",653,13,128,34,14,Style.dim,true);
        ports=C(this,new string[0],783,18,83);
        scan=B(this,"Refresh",873,14,82,RefreshPorts);
        connect=B(this,"Connect",962,14,120,Toggle,true);
        down=Metric(18,"ROVER  /  DOWNLINK",Style.mint);
        up=Metric(287,"BASE  /  UPLINK",Style.blue);
        lat=Metric(556,"ROUND TRIP",Style.ink);
        quality=Metric(825,"PING REPLIES",Style.ink);
        var g=Box(18,158,688,234);
        L(g,"Signal history",15,8,157,29,18,Style.ink,true);
        L(g,"dBm    /    90 pings",177,11,132,24,12,Style.dim);
        L(g,"●  Rover",339,10,79,24,13,Style.mint,true);
        L(g,"●  Base",423,10,86,24,13,Style.blue,true);
        link=L(g,"Idle",521,9,150,26,13,Style.dim,true);link.TextAlign=ContentAlignment.MiddleRight;
        plot.SetBounds(5,44,674,183);g.Controls.Add(plot);
        var r=Box(718,158,364,234);
        L(r,"Radio settings",15,8,164,29,18,Style.ink,true);
        channelButton=B(r,"Channel",195,6,152,()=>{if(DirectWifi)WifiLimit();else ChannelSettings();});
        gated.Add(channelButton);
        L(r,"Transmit rate",15,42,158,21,13,Style.dim);
        L(r,"Power cap",188,42,154,21,13,Style.dim);
        rate=C(r,names,16,66,160);pwr=C(r,new[]{"Low  ·  2 dBm","Normal  ·  11 dBm","High  ·  15 dBm","Custom  ·  18 dBm"},189,66,158);
        rate.Font=Style.Font(13);
        pwr.SelectedIndex=1;
        L(r,"Ping interval (ms)",15,103,158,28,13,Style.dim);
        delay=N(r,250,2000,1000,250,189,104,158);
        radio=L(r,"Awaiting base settings",15,135,340,20,13,Style.dim);
        peerState=L(r,"Rover offline",15,155,340,21,13,Style.dim,true);
        gated.Add(B(r,"Apply",16,183,99,ApplyRadio,true));
        gated.Add(B(r,"Apply + save",123,183,125,()=>ApplySettings(true)));
        gated.Add(B(r,"Defaults",256,183,91,()=>Send("defaults")));
        gated.AddRange(new Control[]{rate,pwr,delay});
        var t=Box(18,404,688,234);
        L(t,"Data rate",15,6,112,32,18,Style.ink,true);
        testState=L(t,"Base to rover",136,9,298,26,13,Style.dim);
        view=B(t,"Serial log",445,7,113,()=>{raw=!raw;ShowData();});
        B(t,"Export",566,7,106,Export);
        L(t,"Sec",15,49,34,28,13,Style.dim);seconds=N(t,1,60,5,1,49,50,59);
        L(t,"Bytes",120,49,46,28,13,Style.dim);size=N(t,1,230,230,10,166,50,67);
        run=B(t,"Run test",253,46,124,()=>Test(false),true);
        all=B(t,"Sweep 5 rates",385,46,157,()=>Test(true));
        stop=B(t,"Stop",550,46,122,StopTest);
        data=new TextBox{Multiline=true,ReadOnly=true,WordWrap=false,ScrollBars=ScrollBars.Both,BackColor=Style.bg,
            ForeColor=Style.ink,Font=new Font("Consolas",13,GraphicsUnit.Pixel),BorderStyle=BorderStyle.None};
        data.SetBounds(15,89,657,131);t.Controls.Add(data);
        var w=Box(718,404,364,234);
        L(w,"Range test",15,6,135,32,18,Style.ink,true);
        rangeTime=L(w,"00:00",171,7,177,31,17,Style.mint,true);rangeTime.TextAlign=ContentAlignment.MiddleRight;
        L(w,"Minutes (0 = manual)",15,43,165,24,13,Style.dim);
        minutes=N(w,0,720,0,1,192,44,68);
        B(w,"Logs",268,41,79,()=>{Directory.CreateDirectory(logRoot);System.Diagnostics.Process.Start("explorer.exe","\""+logRoot+"\"");});
        walk=B(w,"Start range log",16,81,331,ToggleWalk,true);
        landmark=new TextBox{BackColor=Style.field,ForeColor=Style.ink,BorderStyle=BorderStyle.FixedSingle,Font=Style.Font(14),MaxLength=80};
        landmark.SetBounds(16,128,200,28);w.Controls.Add(landmark);
        var mark=B(w,"Mark point",224,125,123,Mark);mark.Enabled=false;mark.Name="Mark";
        rangeStats=L(w,"Record pings and label locations as you walk.",15,163,332,28,13,Style.dim);
        subtitle=L(w,"CSV is saved in Documents\\RangePair.",15,190,334,33,12,Style.dim);
        gated.Add(B(this,"Diagnostics",18,647,111,Diagnostics));
        gated.Add(B(this,"LEDs",137,647,106,LedSettings));
        gated.Add(B(this,"Reset stats",251,647,111,()=>{rangeStats.Text="";rangeTime.Text="00:00";ResetStats();Send("resetstats");}));
        gated.Add(B(this,"Hotspot",370,647,100,Hotspot));
        encryptionButton=B(this,"Encryption",478,647,144,ChangeEncryption);
        gated.Add(encryptionButton);
        notice=L(this,"Choose the base COM port. The rover only needs power.",631,643,450,41,13,Style.dim);
        NetworkPage();RefreshPorts();ShowData();ControlsState();
        timer.Tick+=(o,e)=>TickUsb();timer.Start();
        FormClosing+=(o,e)=>{if(installing){e.Cancel=true;Note("Wait for rover verification.",true);return;}Disconnect();};
    }

    void Unconfirmed(string state,Color color) {
        peerState.Text=state;peerState.ForeColor=color;
        roverCap=lastRate=ap="";
    }
    void RefreshPorts() {
        string previous=ports.SelectedItem as string;
        ports.Items.Clear();ports.Items.AddRange(SerialPort.GetPortNames().OrderBy(s=>s).ToArray());
        if(ports.Items.Count>0)ports.SelectedIndex=previous!=null&&ports.Items.Contains(previous)?ports.Items.IndexOf(previous):0;
    }
    void Note(string s,bool warn=false){notice.Text=s;notice.ForeColor=warn?Style.amber:Style.dim;}
    bool PairedControl(){
        return ready&&Num(lastStatus,"rev")>=627&&Field(lastStatus,"RANGEPAIR_BOARD")=="s3-n16r8"&&Field(lastStatus,"expanded")=="1";
    }
    void WifiLimit(){
        if(!DirectWifi||!PairedControl()||Num(lastStatus,"rev")<631)return;
        using(var f=new Form{Text="Direct Wi-Fi",ClientSize=new Size(448,248),BackColor=Style.bg,
            StartPosition=FormStartPosition.CenterParent,FormBorderStyle=FormBorderStyle.FixedDialog,
            MaximizeBox=false,MinimizeBox=false}){
            L(f,"Maximum Wi-Fi rate",22,14,402,32,19,Style.ink,true);
            var list=C(f,new[]{"Auto  ·  802.11b/g/n","54 Mbps  ·  802.11b/g","11 Mbps  ·  802.11b"},22,58,402);
            string[] speeds={"0","54","11"};
            list.SelectedIndex=Math.Max(0,Array.IndexOf(speeds,Field(lastStatus,"wifimax")));
            L(f,"The base access point reconnects all clients. Keep every rover nearby. If any rover fails to reply in 30 seconds the previous maximum returns.",22,96,402,80,14,Style.dim);
            B(f,"Cancel",22,194,112,()=>f.Close());
            B(f,"Apply and save",240,194,184,()=>{
                if(ready&&DirectWifi&&!testing&&!recording)Send("wifimax "+speeds[list.SelectedIndex]);
                f.Close();
            },true);
            f.ShowDialog(this);
        }
    }
    bool DirectWifi {get {return Field(lastStatus,"transport")=="wifi";}}
    void ControlsState() {
        connect.Text=usb.IsOpen?"Disconnect":"Connect";
        ports.Enabled=scan.Enabled=!usb.IsOpen;
        NetworkControls();
        foreach(Control c in gated)c.Enabled=ready && !testing && !recording && !probing && (!routing || c.Text=="Diagnostics" || c.Text=="Reset stats" || (PairedControl()&&(c==rate||c==pwr||c==delay||c.Text=="Apply"||c.Text=="Apply + save")));
        run.Enabled=all.Enabled=seconds.Enabled=size.Enabled=ready&&!testing&&!recording&&!routing&&!probing;
        if(DirectWifi){
            rate.Enabled=all.Enabled=encryptionButton.Enabled=false;
            channelButton.Enabled=PairedControl()&&Num(lastStatus,"rev")>=631&&!testing&&!recording&&!probing&&!installing;
            channelButton.Text="Wi-Fi maximum";
        }
        stop.Enabled=testing&&!stopping;
        walk.Enabled=ready&&!testing&&!probing;
        walk.Text=recording?"Finish range log":"Start range log";
        minutes.Enabled=!recording;
        landmark.Enabled=landmark.Parent.Controls["Mark"].Enabled=recording;
    }
    // Native USB CDC requires DTR. Keep both control lines low on UART
    // bridges, where they are wired to reset and boot selection.
    static bool IsS3Cdc(string port) {
        try{
            foreach(string pid in new[]{"4001","1001"}){
                using(var devices=Microsoft.Win32.Registry.LocalMachine.OpenSubKey(
                    @"SYSTEM\CurrentControlSet\Enum\USB\VID_303A&PID_"+pid+"&MI_00")){
                    if(devices==null)continue;
                    foreach(string id in devices.GetSubKeyNames())
                        using(var settings=devices.OpenSubKey(id+@"\Device Parameters")){
                            if(settings!=null&&string.Equals(port,settings.GetValue("PortName") as string,StringComparison.OrdinalIgnoreCase))return true;
                        }
                }
            }
        }catch(UnauthorizedAccessException){}catch(System.Security.SecurityException){}catch(IOException){}
        return false;
    }
    void Toggle() {
        if(usb.IsOpen) {Disconnect();return;}
        if(ports.SelectedIndex<0) {Note("No port selected. Plug in the master and refresh.",true);return;}
        try {
            usb.PortName=ports.Text;usb.BaudRate=115200;usb.WriteTimeout=400;
            usb.DtrEnable=usb.RtsEnable=IsS3Cdc(usb.PortName);
            usb.Open();buffer="";lastLine=lastPing=DateTime.Now;
            usbState.Text="Listening on "+ports.Text;usbState.ForeColor=Style.amber;
            Note("Waiting for a RangePair base heartbeat…");ControlsState();
        }catch(Exception e) {Disconnect();Note(e.Message,true);}
    }
    void Disconnect() {
        if(recording)EndWalk();
        if(usb.IsOpen){
            try{
                if(testing)usb.Write("x\n");
                if(sweeping)usb.Write("mode "+original+"\n");
                usb.Close();
            }catch(Exception){}
        }
        ready=testing=sweeping=stopping=false;
        if(installing)progressLabel.Text="Update unconfirmed. Reconnect and check the rover.";probing=routing=installing=hasUplink=false;lastRover=packets.Text="";routePending=DateTime.MinValue;
        usbState.Text="Disconnected";usbState.ForeColor=Style.dim;
        link.Text="Offline";link.ForeColor=Style.dim;
        testState.Text="Base to rover";radio.Text="Awaiting base settings";
        mode=power=roverCap="";
        lastStatus=lightTest=lastRate="";encryptionButton.Text="Encryption";
        ResetStats();ControlsState();
        Unconfirmed("Rover offline",Style.dim);
    }
    void Send(string cmd) {
        if(!usb.IsOpen)return;
        try{usb.Write(cmd+"\n");Log(cmd.StartsWith("relay confirm ")?"> send pair firmware":cmd.StartsWith("probe install ")?"> probe install [signed]":(cmd.StartsWith("uplink ")||cmd.StartsWith("wifi join "))?"> uplink [private]":"> "+cmd);}
        catch(Exception e){Disconnect();Note(e.Message,true);}
    }
    void TickUsb() {
        if(!usb.IsOpen)return;
        try {
            buffer+=usb.ReadExisting();
            int pos;
            while((pos=buffer.IndexOf('\n'))>=0){
                string line=buffer.Substring(0,pos).Trim();buffer=buffer.Substring(pos+1);
                if(line.Length>0)ProcessLine(line);
            }
            if(buffer.Length>4096)buffer="";
            if(!usb.IsOpen)return;
            DateTime now=DateTime.Now;
            if(probing&&(now-probeStart).TotalSeconds>(installing?1000:300)){
                installing=probing=false;Journal("Check timed out. Verify both boards before retrying.");ControlsState();
            }
            if(routePending!=DateTime.MinValue&&now>=routePending){
                routePending=DateTime.MinValue;Send("status");ControlsState();
            }
            if(testing){
                if(now>deadline){EndTest();Note("Test timed out. Check the link and the serial log.",true);}
                else testState.Text=String.Format("{0}   {1:0.0} / {2} s",sweeping?"Rate "+(step+1)+" of 5":"Running",Math.Max(0,(now-testStart).TotalSeconds),burstSeconds);
            }else if((now-lastLine).TotalSeconds>(installing?50:15)){
                Disconnect();Note("No base output. Check the port, power and cable.",true);return;
            }else if(ready && (now-lastPing).TotalSeconds>4){
                link.Text="Waiting";link.ForeColor=Style.amber;
                Unconfirmed("Waiting for rover reply",Style.amber);
                down.Text=up.Text=lat.Text="—";
            }
            if(recording){
                var span=now-start;
                rangeTime.Text=span.ToString(@"hh\:mm\:ss");
                if(minutes.Value>0 && span.TotalMinutes>=(double)minutes.Value)EndWalk();
            }
        }catch(Exception e){Disconnect();Note("Stopped: "+e.Message,true);}
    }
    static string Field(string line,string name) {
        Match m=Regex.Match(line,@"(?:^|\s)"+name+@"=([^\s]+)");
        return m.Success?m.Groups[1].Value:"";
    }
    static double Num(string line,string name){
        string value=Regex.Match(Field(line,name),@"-?\d+(\.\d+)?").Value;
        return value==""?0:double.Parse(value,ci);
    }
    void ProcessLine(string s) {
        lastLine=DateTime.Now;
        if(s.StartsWith("RTK {")){
              if(correctionsUpdate!=null)correctionsUpdate(s);
              if(receiverUpdate!=null)receiverUpdate(s);
              if(wifiUpdate!=null)wifiUpdate(s);
              return;
          }
          Log(s);NetworkLine(s);
        if(s.StartsWith("ROVER ") || s.StartsWith("CONFIRMED ")) {
            Disconnect();Note("That port belongs to the rover. Select the base.",true);return;
        }
        if(s.StartsWith("MASTER ")){
            if(Field(s,"fw")!="2" || s.IndexOf("@MASTER@",StringComparison.OrdinalIgnoreCase)<0) {
                Disconnect();Note("Select the paired RangePair base.",true);return;
            }
            encryptionButton.Text="Encryption"+(Field(s,"enc")==""?"":"   "+Field(s,"enc").ToUpperInvariant());
            encryptionButton.ForeColor=Field(s,"enc")=="off"?Style.amber:Style.ink;
            channelButton.Text="CH "+Field(s,"ch")+"   /   Change";lastStatus=s;lastStatusTime=DateTime.Now;
            ready=true;usbState.Text=usb.PortName+" · Base";usbState.ForeColor=Style.mint;

            string newMode=Field(s,"mode"),newPower=Field(s,"power");
            if(!recording && (mode!=newMode||power!=newPower))ResetStats();
            mode=newMode;power=newPower;
            interval=(int)Num(s,"interval");
            rate.SelectedIndex=Array.IndexOf(modes,mode);pwr.SelectedIndex=Array.IndexOf(powers,power);
            delay.Value=Math.Max(250,Math.Min(2000,interval));
            radio.Text="Base   "+(DirectWifi?(Num(s,"wifimax")>0?"Wi-Fi ≤ "+Field(s,"wifimax")+"M":"Wi-Fi auto"):mode.ToUpperInvariant())+"   /   "+Field(s,"cap")+"   /   "+interval+" ms";
            if(!testing && !recording && !notice.Text.StartsWith("CHANNEL ") && !notice.Text.StartsWith("ENCRYPTION "))Note(DirectWifi?"Wi-Fi adapts up to the chosen maximum. Switch links on the base under Rovers & caster.":routing?(PairedControl()?"Tunnel on. Rate, power and ping timing can change live.":"Stop the tunnel to change radio settings on this firmware."):"Use Tunnel + OTA to test IP routing and update the rover.");
            ControlsState();
        }else if(s.StartsWith("WIFIMAX ")){
            Note(s.Substring(8));
        }else if(s.StartsWith("PING ")){
            if(!ready){Send("status");return;}
            string[] a=s.Split(' ');if(a.Length<5)return;
            lastPing=DateTime.Now;
            Sample p=new Sample{ok=a[2]=="OK",confirmed=Field(s,"confirm")=="1",
                down=(int)Num(s,"down"),up=(int)Num(s,"up"),rtt=Num(s,"rtt")};
            if((a[3]=="wifi")!=DirectWifi)Send("status");
            if(p.ok && a[3]==(DirectWifi?"wifi":mode) && a[4]==power){
                if(Field(s,"rover_ledpermil")!="" && Field(s,"rover_ledpermil")!=Field(lastStatus,"ledpermil"))
                    Note(Field(s,"rover_ledpermil")=="-1"?"Rover independent LED mode or older firmware.":"Syncing rover LED brightness...");
                ap=Field(s,"ap");apSaved=Field(s,"ap_saved");clientCount=Field(s,"clients");
                roverCap=Field(s,"rover_cap");lastRate=Field(s,"last_tx");
                peerState.Text="Rover confirmed   "+(DirectWifi?"Wi-Fi":mode.ToUpperInvariant())+"   /   "+roverCap;peerState.ForeColor=Style.mint;
            }else {ap="";Unconfirmed("Rover unconfirmed  /  retrying",Style.amber);}
            ControlsState();
            sent++;if(p.ok){passed++;sum+=p.rtt;}if(p.confirmed)confirmed++;
            down.Text=p.ok?p.down+" dBm":"—";up.Text=p.ok?p.up+" dBm":"—";
            lat.Text=p.ok?p.rtt.ToString("0.00")+" ms":"—";
            quality.Text=(100.0*passed/sent).ToString("0.0")+"%";
            link.Text=p.confirmed?"●  Confirmed":p.ok?"●  No final ACK":"●  Missed";
            link.ForeColor=p.confirmed?Style.mint:p.ok?Style.amber:Style.red;
            plot.Add(p);
            if(recording){
                string row=String.Join(",",Stamp(),a[1],a[3]=="wifi"&&Num(lastStatus,"wifimax")>0?"wifi"+Field(lastStatus,"wifimax"):a[3],a[4],Field(lastStatus,"ch"),interval.ToString(),p.ok?"1":"0",
                    p.confirmed?"1":"0",p.ok?p.down.ToString():"",p.ok?p.up.ToString():"",
                    p.ok?p.rtt.ToString("0.00",ci):"",Csv(tag),Field(s,"enc")=="on"?"1":Field(s,"enc")=="off"?"0":"");
                File.AppendAllText(file,row+"\r\n");tag="";
                ShowStats();
            }else if(!testing && !rangeStats.Text.StartsWith("Last run"))ShowStats();
        }else if(s.StartsWith("CHANNEL ")||s.StartsWith("ENCRYPTION ")){Note(s,s.Contains("rollback")||s.Contains("unchanged"));if(s.Contains("confirmed")||s.Contains("resolved"))ResetStats();}
        else if(s.StartsWith("HOTSPOT ")||s.StartsWith("TUNNEL ")||s.StartsWith("UPLINK ")||s.StartsWith("UPDATE ")){Note(s);}
        else if(s.StartsWith("START ") && !testing){
            var args=s.Split(' ');
            if(args.Length>=4 && int.TryParse(args[3].TrimEnd('s'),out burstSeconds)){
                testing=true;sweeping=false;testStart=DateTime.Now;deadline=testStart.AddSeconds(burstSeconds+7);
                link.Text="Testing";Unconfirmed("Phone speed test",Style.dim);ControlsState();
                Note("Transfer started by the rover. Heartbeats resume automatically.");
            }
        }else if(s.StartsWith("DIAG tx_failed=")){
            results.Add("   Failed sends "+Field(s,"tx_failed")+"   Missing after queue "+Field(s,"missing_after_queue")+
                        "   Peak "+Field(s,"peak")+"/"+Field(s,"capacity")+
                        "\r\n   Overflow "+Field(s,"overflow")+"   Auth failures "+Field(s,"auth")+
                        "   Old "+Field(s,"stale")+"   Invalid "+Field(s,"invalid")+"   RX errors "+Field(s,"rx_errors"));
        }else if(s.StartsWith("RESULT ")){
            string row=String.Format(ci,"{0:HH:mm:ss}  {1,-6} {2,-7} {3,5} {4,7} {5,7} {6,8} {7,10:F1}",
                DateTime.Now,Field(s,"mode"),Field(s,"power"),Field(s,"payload"),Field(s,"sent"),
                Field(s,"received"),Field(s,"loss"),Num(s,"goodput"));
            results.Add(row+"  "+Field(s,"enc"));ShowData();
            try{
                Directory.CreateDirectory(logRoot);
                string path=Path.Combine(logRoot,"speed-v5.csv");
                string cols="mode power cap payload time sent mac_ack received loss goodput fps last_tx code";
                if(!File.Exists(path))File.AppendAllText(path,"time_local,mode,power,cap_dBm,bytes,seconds,sent,mac_ack,received,loss_percent,kbps,packets_s,last_tx,code,stopped,espnow_encrypted\r\n");
                var vals=cols.Split(' ').Select(k=>k=="mac_ack"&&Field(s,"mode")=="wifi"?"":k=="mode"&&Field(s,k)=="wifi"&&Num(lastStatus,"wifimax")>0?"wifi"+Field(lastStatus,"wifimax"):k=="mode"||k=="power"||k=="last_tx"||k=="code"?Field(s,k):Num(s,k).ToString(ci));
                File.AppendAllText(path,Stamp()+","+String.Join(",",vals)+","+s.Contains(" stopped")+","+(Field(s,"enc")=="on"?"1":Field(s,"enc")=="off"?"0":"")+"\r\n");
                Note("Result saved to Documents\\RangePair\\speed-v5.csv");
            }catch(Exception ex){Note(ex.Message,true);}
            if(sweeping && !stopping && ++step<modes.Length)NextTest();
            else EndTest();
        }else if(s.StartsWith("ERROR") || s.Contains("failed:")){
            if(testing)EndTest();Note(s,true);
        }else if(s.StartsWith("LIGHTS")){
            lightTest=Field(s,"reply")=="1"?"Master "+Field(s,"master")+"     Rover "+Field(s,"rover"):"No rover response";
            Note(s,Field(s,"reply")!="1");
        }else if(s.StartsWith("Saved"))Note(s);
    }
    void ResetStats() {
        sent=passed=confirmed=0;sum=0;
        plot.series.Clear();plot.Invalidate();
        quality.Text=lat.Text=up.Text=down.Text="—";link.Text="Waiting";link.ForeColor=Style.dim;
        lastRate=roverCap="";
        Unconfirmed(testing?"Rover  /  speed test":"Waiting for rover reply",Style.dim);
        if(!rangeStats.Text.StartsWith("Last run")){rangeStats.Text="Waiting for a ping…";subtitle.Text="CSV is saved in Documents\\RangePair.";}
    }
    void ShowStats() {
        rangeStats.Text=String.Format("{0}/{1} replies     {2} missed     {3} confirmed",passed,sent,sent-passed,confirmed);
        subtitle.Text=String.Format("Mean RTT  {0}    /    Loss  {1:0.0}%",passed>0?(sum/passed).ToString("0.00")+" ms":"—",sent>0?(sent-passed)*100.0/sent:0);
    }

    bool ApplySettings(bool save=false) {
        if(rate.SelectedIndex<0||pwr.SelectedIndex<0)return false;
        if(pwr.SelectedIndex>=2 && MessageBox.Show(this,
            "This power cap applies to both boards. Include antenna gain and cable losses when checking your local limits.\n\nApply "+pwr.Text+"?",
            "Check transmit power",MessageBoxButtons.OKCancel,MessageBoxIcon.Information)!=DialogResult.OK)return false;
        if(PairedControl()){
            Send("rpcmd 1 "+rate.SelectedIndex+" "+pwr.SelectedIndex+" "+(int)delay.Value+" "+(save?"1":"0"));
            Note("Checking settings on both boards. Four missed replies restore the previous radio.");
        }else{
            if(routing)return false;
            Send("mode "+modes[rate.SelectedIndex]);Send("power "+powers[pwr.SelectedIndex]);Send("interval "+delay.Value);
            if(save)Send("save");
        }
        return ready;
    }
    void SetupWizard(){
        using(var dialog=new Form{Text="RangePair setup",ClientSize=new Size(510,328),
            BackColor=Style.bg,StartPosition=FormStartPosition.CenterParent,
            FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,MinimizeBox=false})
        using(var refresh=new System.Windows.Forms.Timer{Interval=400}){
            int step=0;
            var count=L(dialog,"",24,16,450,24,13,Style.dim,true);
            var title=L(dialog,"",24,46,460,40,22,Style.ink,true);
            var task=C(dialog,new[]{"Range walk","Speed test","RTK corrections","IP tunnel","RTK + IP tunnel"},24,104,460);
            task.SelectedIndex=4;
            var serial=C(dialog,new string[0],24,173,169);
            Action scanPorts=()=>{
                if(!usb.IsOpen)RefreshPorts();
                serial.Items.Clear();
                foreach(object port in ports.Items)serial.Items.Add(port);
                serial.SelectedIndex=ports.SelectedIndex;
            };
            scanPorts();
            var rescan=B(dialog,"Refresh",203,171,112,scanPorts);
            var attach=B(dialog,"Connect base",325,171,159,()=>{
                if(usb.IsOpen||serial.SelectedIndex<0)return;
                ports.SelectedItem=serial.SelectedItem;
                Toggle();
            });
            var info=L(dialog,"",24,140,460,74,15,Style.dim);
            var state=L(dialog,"",24,211,460,38,14,Style.mint,true);
            var next=B(dialog,"Continue",300,268,184,delegate {},true);
            var back=B(dialog,"Exit",24,268,104,delegate {});
            Action draw=()=>{
                bool live=ready && (DateTime.Now-lastPing).TotalSeconds<5 && link.ForeColor==Style.mint && ap!="";
                bool allowed=live&&!testing&&!probing&&!installing&&!recording&&(!routing||task.SelectedIndex>=2);
                count.Text="SETUP    /    "+(step+1)+" of 3";
                title.Text=step==0?"Choose a task":step==1?"Check the radio link":task.Text;
                task.Visible=step==0;
                serial.Visible=rescan.Visible=attach.Visible=step==1&&!usb.IsOpen;
                attach.Enabled=serial.SelectedIndex>=0;
                info.Top=step==0?140:94;
                info.Text=step==0?"Use the base COM port for Windows control. Power both boards with antennas attached.":
                    step==1?"Check that the rover replies to the base. Finish active tests and recordings before continuing.":
                    new[]{"For distance, try Long range 250 kbps. Set the rate under Radio settings, then start a range log.",
                    "Select the packet size and duration under Data rate. Compare rates with a sweep.",
                    "Check the receiver pins and baud rates at each end before enabling corrections.",
                    "Enable encryption on the pair. Start the tunnel and check both endpoints.",
                    "Match the GPS baud rates and save. Start the IP tunnel in the same window. Corrections have priority and stay active."}[task.SelectedIndex];
                state.Text=!ready?(usb.IsOpen?"Waiting for the base on "+usb.PortName:"Choose the base COM port in the link check."):!live?"Waiting for a confirmed rover ping…":
                    !allowed?"Finish the active operation or stop the tunnel first.":"Rover confirmed    /    "+mode.ToUpperInvariant()+"    /    "+lat.Text;
                state.ForeColor=allowed?Style.mint:Style.amber;
                next.Enabled=step==0||allowed;
                next.Text=step<2?"Continue":new[]{"Open monitor","Open data rate","Open RTK settings","Open tunnel","Set up both"}[task.SelectedIndex];
                back.Text=step==0?"Exit":"Back";
            };
            int open=-1;
            back.Click+=(o,e)=>{if(step==0)dialog.Close();else {step--;draw();}};
            next.Click+=(o,e)=>{draw();if(!next.Enabled)return;if(step<2){step++;draw();}else{open=task.SelectedIndex;dialog.Close();}};
            refresh.Tick+=(o,e)=>draw();draw();refresh.Start();dialog.ShowDialog(this);refresh.Stop();
            if(open<0)return;
            SelectPage(open>=2);
            if(open==2||open==4)Corrections();else if(open==0)walk.Focus();else if(open==1)seconds.Focus();
        }
    }
    void ApplyRadio(){ApplySettings();}
    void Test(bool sweep) {
        if(!ready||testing||recording||(sweep&&DirectWifi))return;
        if(rate.SelectedIndex!=Array.IndexOf(modes,mode)||pwr.SelectedIndex!=Array.IndexOf(powers,power)||delay.Value!=interval){
            Note("Apply your pending settings before running a test.",true);return;
        }
        testing=true;stopping=false;sweeping=sweep;original=mode;step=0;burstSeconds=(int)seconds.Value;
        raw=false;ShowData();ControlsState();NextTest();
    }
    void NextTest() {
        if(sweeping)Send("mode "+modes[step]);
        link.Text="Testing";link.ForeColor=Style.blue;
        Unconfirmed("Rover  /  speed test",Style.dim);
        down.Text=up.Text=lat.Text="—";
        Note("Heartbeats pause during the transfer. Results use payload received at the rover.");
        testStart=DateTime.Now;deadline=testStart.AddSeconds(burstSeconds+7);
        Send("test "+burstSeconds+" "+size.Value);
    }
    void StopTest(){stopping=true;Send("x");ControlsState();}
    void EndTest() {
        if(sweeping)Send("mode "+original);
        testing=sweeping=stopping=false;testState.Text="Base to rover";ControlsState();
        link.Text="Waiting";lastLine=lastPing=DateTime.Now;
        Unconfirmed("Waiting for rover reply",Style.dim);
    }
    string Stamp(){return DateTimeOffset.Now.ToString("o");}
    string Csv(string text){
        if(Regex.IsMatch(text,@"^\s*[=+\-@]"))text="'"+text;
        return "\""+text.Replace("\"","\"\"")+"\"";
    }
    void ToggleWalk() {
        if(recording){EndWalk();return;}
        if(rate.SelectedIndex!=Array.IndexOf(modes,mode)||pwr.SelectedIndex!=Array.IndexOf(powers,power)||delay.Value!=interval){
            Note("Apply your pending settings before logging.",true);return;
        }
        try{
            Directory.CreateDirectory(logRoot);
            file=Path.Combine(logRoot,"range-"+DateTime.Now.ToString("yyyyMMdd-HHmmss-fff")+".csv");
            File.WriteAllText(file,"time_local,sequence,mode,power,channel,interval_ms,reply,confirm_ack,rover_dBm,master_dBm,rtt_ms,location,espnow_encrypted\r\n",new UTF8Encoding(true));
            tag="";landmark.Clear();start=DateTime.Now;recording=true;
            ResetStats();ShowStats();ControlsState();Send("resetstats");
            Note("Recording every ping. Enter a location and click Mark point to tag the next ping.");
        }catch(Exception e){Note(e.Message,true);}
    }
    void Mark(){
        tag=landmark.Text.Trim();
        if(tag=="")tag="Waypoint "+DateTime.Now.ToString("HH:mm:ss");
        landmark.Clear();Note("Next ping marked: "+tag);
    }
    void EndWalk() {
        recording=false;ControlsState();
        rangeStats.Text=String.Format("Last run   {0}/{1} replies   ·   {2} missed",passed,sent,sent-passed);
        subtitle.Text="Mean RTT  "+(passed>0?(sum/passed).ToString("0.00")+" ms":"—")+"   /   "+confirmed+" confirmed";
        Note("Saved "+file);
    }
    void Log(string s) {
        events.Add(DateTime.Now.ToString("HH:mm:ss")+"  "+s);
        if(events.Count>600)events.RemoveAt(0);
        if(raw)ShowData();
    }
    void ShowData() {
        view.Text=raw?"Results":"Serial log";
        data.Text=raw?String.Join("\r\n",events):
            " Time      Mode   Power   Bytes    Sent     Rcv     Loss       kbps  Enc\r\n"+
            (results.Count==0?"\r\n Run one rate or compare all five. Pings resume automatically.":String.Join("\r\n",results.AsEnumerable().Reverse()));
        data.SelectionStart=raw?data.Text.Length:0;data.SelectionLength=0;data.ScrollToCaret();
    }
    void Export() {
        using(var dialog=new SaveFileDialog{FileName=raw?"serial.txt":"throughput.txt",Filter="Text file|*.txt"}){
            if(dialog.ShowDialog()==DialogResult.OK)try{File.WriteAllText(dialog.FileName,data.Text);}
            catch(Exception ex){Note(ex.Message,true);}
        }
    }
    void LedSettings(){
        using(var d=new Form())
        using(var t=new System.Windows.Forms.Timer()){
            d.Text="RangePair  /  Status LEDs";d.ClientSize=new Size(608,622);
            d.StartPosition=FormStartPosition.CenterParent;d.FormBorderStyle=FormBorderStyle.FixedDialog;
            d.BackColor=Style.bg;d.MaximizeBox=d.MinimizeBox=false;
            L(d,"Status LEDs",20,13,300,36,22,Style.ink,true);
            var side=C(d,new[]{"Base","Rover"},390,16,194);
            var status=L(d,"Waiting for board…",20,54,564,44,14,Style.mint);
            var modes=new[]{"Off","Confirmed ping","Signal strength","Operating mode","RTCM freshness","GPS fix","GPS satellites used","RTCM satellites (MSM)","Tunnel traffic"};
            L(d,"Single LED · PWM pattern",20,102,310,24,14,Style.dim);
            var pwm=C(d,modes,20,130,270);
            B(d,"PWM brightness",313,124,271,PwmBrightness);
            L(d,"RGB data pin · 0 disables",20,181,278,24,14,Style.dim);
            var pin=C(d,new string[0],20,208,270);
            L(d,"Base colour brightness (%)",313,181,271,24,14,Style.dim);
            var level=N(d,0,100,5,1,313,208,271);
            level.DecimalPlaces=1;level.Increment=0.1m;
            L(d,"RGB mode",20,251,270,24,14,Style.dim);
            var rgb=C(d,modes.Concat(new[]{"Signal + active services","Fix + satellite count","Fix + correction age","IP direction","Signal + GPS fix"}).ToArray(),20,279,270);
            L(d,"Colour order",313,251,271,24,14,Style.dim);
            var order=C(d,new[]{"GRB (standard)","RGB","RBG","GBR","BRG","BGR"},313,279,271);
            L(d,"Flash over colour",20,318,270,24,14,Style.dim);
            var trigger=C(d,new[]{"Off","Confirmed ping","Packet received","Services (1 RTK, 2 IP, 3 both)","Fix colour on ping","RTCM age on ping","IP direction","Satellites (1 per 5, max 5)"},20,346,270);
            L(d,"Flash brightness (%)",313,318,271,24,14,Style.dim);
            var flash=N(d,0,100,5,1,313,346,271);
            flash.DecimalPlaces=1;flash.Increment=0.1m;
            bool enhanced=false;
            var hint=L(d,"",20,389,564,80,14,Style.dim);
            var result=L(d,"Save first. Test cycles red, green, blue at saved brightness.",20,537,564,68,14,Style.mint);
            var help=new[]{"No automatic light.","Green on confirmed pings.","Red below -85 dBm, amber to -71, green from -70.","White link, green RTK, blue tunnel, cyan both, purple busy, red lost.","Green under 2 s, amber under 5 s, red waiting or stale.","Red no fix, blue standard, amber float, green RTK fixed.","GGA satellites used. Red below 6, amber 6–11, green 12+.","One MSM constellation. Red below 6, amber 6–11, green 12+.","Blue on IP traffic.","Signal with 1 RTK, 2 IP or 3 combined dark ticks every 4 s.","Fix colour with a tick per 5 satellites, up to 5 ticks.","Fix colour, amber at 2 s, double red after 5 s.","Blue sending, cyan receiving, white both.","Signal for 3 s, then fix for 1 s."};
            string key="",pending="",token="";
            DateTime seen=DateTime.MinValue,sent=seen;
            int[] saved=null;
            Func<int[]> values=()=>new[]{pwm.SelectedIndex,pin.SelectedIndex<0?0:int.Parse(pin.Text),rgb.SelectedIndex,decimal.ToInt32(level.Value*10),order.SelectedIndex,trigger.SelectedIndex,decimal.ToInt32(flash.Value*10)};
            Action<bool> submit=test=>{
                if(saved==null||pending!=""||token==""||(DateTime.Now-seen).TotalSeconds>4)return;
                var v=values();
                if(!test&&v[1]!=0&&v[1]!=saved[1]&&MessageBox.Show(d,"Check that GPIO "+v[1]+" is connected to the RGB pixel on "+side.Text+". Continue?","Save LED settings",MessageBoxButtons.OKCancel)!=DialogResult.OK)return;
                if(saved==null||token==""||(DateTime.Now-seen).TotalSeconds>4)return;
                pending=token;sent=DateTime.Now;side.Enabled=false;result.Text="Waiting for "+side.Text+"…";
                Send("gp "+side.SelectedIndex+" "+pending+" "+(test?"0 65533 0 0 0":(v[3]+1024*v[6]+1048576*v[5])+(enhanced?" 65531 ":" 65534 ")+v[0]+" "+(v[2]+v[4]*16)+" "+v[1]));
            };
            var save=B(d,"Save on selected board",20,479,270,()=>submit(false),true);
            var check=B(d,"Test saved LEDs",313,479,271,()=>submit(true));
            Action controls=()=>{
                bool live=saved!=null&&(DateTime.Now-seen).TotalSeconds<4&&pending=="";
                if((DateTime.Now-seen).TotalSeconds>=4&&saved!=null)status.Text="Waiting for board…";
                side.Enabled=pending=="";
                pwm.Enabled=pin.Enabled=live;
                level.Enabled=order.Enabled=rgb.Enabled=live&&pin.SelectedIndex>0;
                var v=values();
                trigger.Enabled=enhanced&&rgb.Enabled;
                flash.Enabled=trigger.Enabled&&v[5]>0;
                bool valid=live&&v[0]>=0&&v[2]>=0&&v[4]>=0&&v[5]>=0&&(enhanced||v[4]<2)&&pin.SelectedIndex>=0;
                save.Enabled=valid&&!v.SequenceEqual(saved);check.Enabled=valid&&!save.Enabled;
                hint.Text=(pin.SelectedIndex>0&&v[2]>=0?help[v[2]]:"Choose a free pin for a WS2812 pixel. Check GPIO 48 or 38 on S3.")+"\nPWM uses 1–3 flashes for status. GPS modes need GGA on RX.";
            };
            side.SelectedIndexChanged+=(o,e)=>{key=token="";saved=null;result.Text="";controls();Send("rtk");};
            foreach(var box in new[]{pin,rgb,pwm,order,trigger})box.SelectedIndexChanged+=(o,e)=>controls();
            level.ValueChanged+=(o,e)=>controls();flash.ValueChanged+=(o,e)=>controls();
            receiverUpdate=s=>{
                int i=side.SelectedIndex;
                var g=Regex.Match(s,"\"gps"+i+"\":\\[([0-9,]+),").Groups[1].Value.Split(',');
                var a=Regex.Match(s,"\"light"+i+"\":\\[([-0-9,]+)\\]").Groups[1].Value.Split(',');
                if(g.Length!=7||g[0]=="0"||(a.Length!=11&&a.Length!=13)||!s.Contains("\"enc\":1")||s.Contains("\"io\":2")){
                    saved=null;key=token="";controls();status.Text="Needs v6.36 on both boards, encryption on and USB injection off.";return;
                }
                seen=DateTime.Now;token=g[0];
                status.Text="PWM GPIO "+g[5]+"   /   "+(a[8]=="0"?"No ping":a[8]+" dBm")+"   /   GGA "+(a[6]=="-1"?"—":a[6]+" used")+"   /   MSM "+(a[7]=="-1"?"—":a[7]);
                enhanced=a.Length==13;
                saved=a.Take(5).Concat(enhanced?a.Skip(11):new[]{"0","0"}).Select(x=>int.Parse(x)).ToArray();
                var next=string.Join("/",g.Skip(2).Take(4).Concat(a.Take(5)).Concat(a.Skip(11)));
                if(next!=key){
                    key=next;pin.Items.Clear();pin.Items.Add("0");
                    foreach(var p in OutputPins(g[2]).Split(' '))if(p!="0"&&!g.Skip(3).Take(3).Contains(p))pin.Items.Add(p);
                    pin.SelectedItem=a[1];pwm.SelectedIndex=saved[0];rgb.SelectedIndex=saved[2];level.Value=saved[3]/10m;order.SelectedIndex=saved[4];trigger.SelectedIndex=saved[5];flash.Value=saved[6]/10m;
                }
                if(pending!=""&&pending==g[1]){
                    result.Text=g[6]=="7"?"Saved on "+side.Text+".":g[6]=="8"?"Testing for 3 seconds. Red, green, blue.":"Board busy or pin unavailable. Check wiring and retry.";
                    pending="";
                }
                controls();
            };
            t.Interval=900;t.Tick+=(o,e)=>{
                if(pending!=""&&(DateTime.Now-sent).TotalSeconds>7){pending="";result.Text="No confirmation. Check the board.";}
                controls();if(ready&&!testing&&!probing)Send("rtk");
            };
            try{controls();t.Start();Send("rtk");d.ShowDialog(this);}finally{t.Stop();receiverUpdate=null;}
        }
    }
    void PwmBrightness(){
        if(Field(lastStatus,"ledpermil")==""){Send("lights");Note("Brightness needs v5 on both boards. Running the LED test.");return;}
        using(var d=new Form()){
            d.Text="RangePair  /  PWM brightness";d.ClientSize=new Size(442,209);
            d.StartPosition=FormStartPosition.CenterParent;d.FormBorderStyle=FormBorderStyle.FixedDialog;
            d.BackColor=Style.bg;d.MaximizeBox=d.MinimizeBox=false;
            L(d,"PWM LEDs (%)",20,16,242,36,17,Style.ink,true);
            var value=N(d,0,100,0,1,289,20,128);
            value.DecimalPlaces=1;value.Increment=0.1m;value.Value=(decimal)Num(lastStatus,"ledpermil")/10m;
            L(d,"5 kHz hardware PWM. Try 1% at night or 0 to turn both off. The master saves immediately and syncs the rover on the next successful ping.",20,60,402,80,14,Style.dim);
            B(d,"Test current LEDs",20,153,174,()=>Send("lights"));
            B(d,"Save on both",230,153,187,()=>{
                if(!ready||testing||recording)return;
                Send("brightness "+value.Value.ToString("0.0",ci));d.Close();
            },true);
            d.ShowDialog(this);
        }
    }
    void ChangeEncryption(){
        string current=Field(lastStatus,"enc");
        if(current!="on"&&current!="off"){Note("Encryption control needs v5 on both boards.",true);return;}
        string next=current=="on"?"off":"on";
        string prompt="Turn ESP-NOW encryption "+next+" and save on both boards?\n\n";
        prompt+=(next=="off"?"Radio traffic will be readable to nearby receivers until you switch it back on. The Wi-Fi hotspot stays password protected.":"The pair will use CCMP with its provisioned keys.");
        if(MessageBox.Show(this,prompt,"ESP-NOW encryption",MessageBoxButtons.OKCancel,
            next=="off"?MessageBoxIcon.Warning:MessageBoxIcon.Information,MessageBoxDefaultButton.Button2)!=DialogResult.OK)return;
        if(!ready||testing||recording||current!=Field(lastStatus,"enc"))return;
        Send("encryption "+next+" confirm");
        Unconfirmed("Checking encryption on both boards",Style.amber);
    }
    void ChannelSettings(){
        if(Num(lastStatus,"build")<4){Note("Both boards need v4 firmware for channel changes.",true);return;}
        using(var dlg=new Form()){
            dlg.Text="RangePair   /   2.4 GHz channel";dlg.ClientSize=new Size(475,248);
            dlg.StartPosition=FormStartPosition.CenterParent;dlg.FormBorderStyle=FormBorderStyle.FixedDialog;
            dlg.BackColor=Style.bg;dlg.MaximizeBox=dlg.MinimizeBox=false;
            L(dlg,"Move both boards",20,14,400,34,21,Style.ink,true);
            L(dlg,"Both boards must be in range. The hotspot will disconnect briefly. The new channel is saved after a two-way check.",20,55,430,63,14,Style.dim);
            int from=(int)Num(lastStatus,"ch");
            L(dlg,"Current channel   "+from,20,126,200,30,15,Style.mint,true);
            var sel=C(dlg,Enumerable.Range(1,11).Select(n=>"Channel "+n).ToArray(),241,128,205);
            sel.SelectedIndex=from-1;
            B(dlg,"Cancel",20,188,145,()=>dlg.Close());
            B(dlg,"Move and save",241,188,205,()=>{
                int target=sel.SelectedIndex+1;
                if(target==from){dlg.Close();return;}
                if(!ready||testing||recording||from!=(int)Num(lastStatus,"ch")){dlg.Close();Note("Check active settings and try again.",true);return;}
                if(MessageBox.Show(dlg,"Confirm channel "+from+" to "+target+" on the master, rover and hotspot?","Confirm move",MessageBoxButtons.OKCancel)!=DialogResult.OK)return;
                Send("channel "+target+" confirm");Unconfirmed("Waiting for channel check",Style.amber);dlg.Close();
            },true);
            dlg.ShowDialog(this);
        }
    }
    void Hotspot(){
        if(Num(lastStatus,"build")<3){Note("Hotspot control requires v3 firmware on both boards.",true);return;}
        using(var dialog=new Form())
        using(var update=new Timer{Interval=250}){
            dialog.Text="RangePair   /   Rover hotspot";
            dialog.BackColor=Style.bg;dialog.ForeColor=Style.ink;dialog.StartPosition=FormStartPosition.CenterParent;
            dialog.FormBorderStyle=FormBorderStyle.FixedDialog;dialog.MaximizeBox=dialog.MinimizeBox=false;
            dialog.ClientSize=new Size(510,634);
            string[] png={"@JOIN_QR@","@OPEN_QR@"};
            for(int i=0;i<2;i++){
                using(var stream=new MemoryStream(Convert.FromBase64String(png[i])))
                using(var img=Image.FromStream(stream)){
                    var qr=new PictureBox{Image=new Bitmap(img),SizeMode=PictureBoxSizeMode.Normal};
                    qr.SetBounds(22+i*247,401,205,205);
                    dialog.Controls.Add(qr);
                    qr.Disposed+=(sender,e)=>qr.Image.Dispose();
                    L(dialog,i==0?"1    Initial Wi-Fi":"2    Open dashboard",22+i*247,369,205,28,14,Style.mint,true);
                }
            }
            L(dialog,"Phone dashboard",19,13,345,42,22,Style.ink,true);
            var state=L(dialog,"Checking rover…",19,58,454,30,15,Style.mint,true);
            L(dialog,"Wi-Fi network",19,102,150,26,14,Style.dim);
            L(dialog,"@SSID@",171,102,295,26,15,Style.ink,true);
            L(dialog,"Initial password",19,136,150,26,14,Style.dim);
            var key=new TextBox{Text="@PASSWORD@",ReadOnly=true,UseSystemPasswordChar=true,
                BackColor=Style.bg,ForeColor=Style.ink,BorderStyle=BorderStyle.None,Font=Style.Font(16,true)};
            key.SetBounds(174,140,191,27);dialog.Controls.Add(key);
            Button reveal=null;
            reveal=B(dialog,"Show",375,134,94,()=>{key.UseSystemPasswordChar=!key.UseSystemPasswordChar;reveal.Text=key.UseSystemPasswordChar?"Show":"Hide";});
            L(dialog,"On your phone",19,176,150,26,14,Style.dim);
            L(dialog,"https://192.168.4.1/",171,176,295,26,15,Style.ink,true);
            L(dialog,"Change passwords at 192.168.4.1/access",19,213,300,35,14,Style.dim);
            B(dialog,"Web login",323,211,146,()=>MessageBox.Show(dialog,
                "Compare the browser certificate SHA-256 fingerprint before signing in.\n\n@DASH_FINGERPRINT@\n\nUsername   admin\nInitial password   @DASH_PASSWORD@\n\nOn rover Wi-Fi, open https://192.168.4.1/access to change the dashboard and hotspot passwords. Saved passwords replace these defaults and the initial join QR.",
                "RangePair   /   HTTPS dashboard",MessageBoxButtons.OK,MessageBoxIcon.Information));
            var save=new CheckBox{Text="Remember after rover restart",Checked=true,ForeColor=Style.ink,Font=Style.Font(14)};
            save.SetBounds(21,268,445,32);dialog.Controls.Add(save);
            Action<bool> set=on=>{
                if(!on && clientCount!="0" && MessageBox.Show(dialog,"Disconnect the phone from the rover?","Hotspot",MessageBoxButtons.OKCancel)!=DialogResult.OK)return;
                Send("hotspot "+(on?"on":"off")+(save.Checked?" save":""));ap="";
            };
            var onBtn=B(dialog,"Turn on",21,331,133,()=>set(true),true);
            var offBtn=B(dialog,"Turn off",165,331,133,()=>set(false));
            B(dialog,"Close",345,331,124,()=>dialog.Close());
            Action draw=()=>{
                bool heard=ready&&ap!="";
                state.Text=heard?((ap=="1"?"On":"Off")+"   /   After restart: "+(apSaved=="1"?"on":"off")+"   /   Clients: "+clientCount):"Waiting for rover confirmation";
                state.ForeColor=heard?Style.mint:Style.amber;
                onBtn.Enabled=offBtn.Enabled=heard&&!testing;
            };
            draw();update.Tick+=(o,e)=>draw();update.Start();dialog.ShowDialog(this);update.Stop();
        }
    }
    static string FirmwareLabel(string status){
        var revision=Num(status,"rev");
        string major=Field(status,"build");
        return "v"+(revision>0?Revision(revision):major==""?"2":major);
    }
    void Diagnostics(){
        using(var window=new Form())
        using(var update=new Timer{Interval=200}){
            window.Text="RangePair   /   Diagnostics";
            window.BackColor=Style.bg;window.ForeColor=Style.ink;
            window.ClientSize=new Size(560,473);window.StartPosition=FormStartPosition.CenterParent;
            window.FormBorderStyle=FormBorderStyle.FixedDialog;window.MaximizeBox=false;window.MinimizeBox=false;
            L(window,"Link diagnostics",19,10,290,44,22,Style.ink,true);
            var state=L(window,"",314,14,224,35,15,Style.mint,true);
            state.TextAlign=ContentAlignment.MiddleRight;
            var keys=new[]{"Master","Paired rover","Channel","Last master TX","TX caps","Session replies","Final ACKs","Master uptime","Free heap","PWM LED test"};
            var fields=new Label[keys.Length];
            for(int i=0;i<keys.Length;i++){
                int y=59+i*32;
                L(window,keys[i],21,y,153,28,14,Style.dim);
                fields[i]=L(window,"",180,y,365,28,14,Style.ink,true);
            }
            L(window,"The LED test uses the saved brightness for three seconds.",19,379,522,29,13,Style.dim);
            var check=B(window,"Test both LEDs",21,421,163,()=>{lightTest="Waiting…";Send("lights");},true);
            var refresh=B(window,"Refresh",194,421,131,()=>Send("status"));
            B(window,"Close",411,421,127,()=>window.Close());
            Action draw=()=>{
                state.Text=ready?link.Text:"Disconnected";state.ForeColor=ready?link.ForeColor:Style.red;
                check.Enabled=refresh.Enabled=ready;
                if(!ready){foreach(var f in fields)f.Text="—";return;}
                fields[0].Text=Field(lastStatus,"mac")+"    /    "+usb.PortName+"    /    "+FirmwareLabel(lastStatus);
                fields[1].Text=Field(lastStatus,"peer").ToUpperInvariant();
                fields[2].Text=Field(lastStatus,"ch")+"    /    2.4 GHz    /    ESP-NOW unicast";
                fields[3].Text=lastRate==""?"Waiting for reply":lastRate;
                fields[4].Text="Master "+Field(lastStatus,"cap")+"     Rover "+(roverCap==""?"—":roverCap);
                fields[5].Text=passed+" of "+sent+"     /     "+(sent-passed)+" missed";
                fields[6].Text=confirmed+" of "+passed+" replies";
                fields[7].Text=TimeSpan.FromSeconds(Math.Floor(Num(lastStatus,"uptime")+(DateTime.Now-lastStatusTime).TotalSeconds)).ToString();

                fields[8].Text=(Num(lastStatus,"heap")/1024).ToString("0.0")+" KiB at last refresh";
                fields[9].Text=lightTest==""?"5 kHz PWM   /   "+(Field(lastStatus,"ledpermil")==""?"25":(Num(lastStatus,"ledpermil")/10).ToString("0.#"))+"%":lightTest;
            };
            Send("status");draw();update.Tick+=(o,e)=>draw();update.Start();
            window.ShowDialog(this);update.Stop();
        }
    }
    [STAThread]
    static void Main(string[] args) {
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        var dashboard=new Dashboard();
        if(args.Length==2 && args[0]=="--connect" && dashboard.ports.Items.Contains(args[1])){
            dashboard.ports.SelectedItem=args[1];
            dashboard.Shown+=(o,e)=>dashboard.Toggle();
        }
        Application.Run(dashboard);
    }
}
