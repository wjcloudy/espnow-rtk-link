package uk.rangepair.field;

import android.app.*;
import android.content.*;
import android.hardware.usb.*;
import android.os.*;
import android.view.WindowManager;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicBoolean;
import org.json.JSONObject;

final class BoardUsb implements RomFlasher.Port {
    private static final String ACCESS="uk.rangepair.field.USB_ACCESS";
    private final Main host;
    private final UsbManager manager;
    private UsbDevice device;
    private UsbDeviceConnection connection;
    private UsbInterface uart;
    private UsbEndpoint input,output;
    private boolean registered,serialMode;
    private volatile boolean stopped;
    private final byte[] incoming=new byte[2048];
    private int pos,end;
    private final Object serialLock=new Object();
    private String line(long until)throws Exception{
        ByteArrayOutputStream buf=new ByteArrayOutputStream();
        while(SystemClock.elapsedRealtime()<until){
            if(pos>=end){
                pos=0;end=receive(incoming,120);
                if(end<=0)continue;
            }
            int b=incoming[pos++]&255;
            if(b==10)return buf.toString("US-ASCII").trim();
            if(b!=13&&buf.size()<6000)buf.write(b);
        }
        throw new IOException("Rover timed out. Install v6 and check the data cable.");
    }
    String transact(String path,String body)throws IOException{
        synchronized(serialLock){
            try{
                if(connection==null)throw new IOException("USB disconnected");
                boolean csv=path.equals("walk.csv");
                String cmd=path.equals("rtk/state")?"rtk":path.equals("rtk")?(body.startsWith("wifi ")||body.startsWith("gp ")?body:"rtk "+(body.startsWith("output ")?body:"set "+body)):csv?"rpcsv":path.equals("state")?"rpstate":"rpcmd "+body;
                transmit((cmd+"\n").getBytes(StandardCharsets.US_ASCII));
                long until=SystemClock.elapsedRealtime()+(csv?15000:2000);
                StringBuilder rows=null;
                while(true){
                    String s=line(until);
                    if(s.equals("RP ERROR"))throw new IOException("Rover rejected request");
                    if(csv){
                        if(s.equals("RP CSV"))rows=new StringBuilder();
                        else if(rows!=null&&s.equals("RP END"))return rows.toString();
                        else if(rows!=null&&rows.length()<150000)rows.append(s).append('\n');
                    }else if(path.equals("rtk/state")&&s.startsWith("RTK {"))return s.substring(4);
                    else if(path.equals("state")&&s.startsWith("RP {"))return s.substring(3);
                    else if(body!=null&&s.equals("RP OK"))return "Queued";
                }
            }catch(Exception e){throw new IOException(e.getMessage());}
        }
    }
    void shutdown(){
        stopped=true;unregister();
        if(Link.usb==this)Link.io.execute(()->disconnect("USB closed."));
    }
    void disconnect(String reason){
        synchronized(serialLock){
            if(Link.usb==this){Link.usb=null;Link.at=0;}
            if(connection!=null&&serialMode){
                try{if(uart!=null)connection.releaseInterface(uart);}catch(Exception ignored){}
                connection.close();connection=null;
            }
            serialMode=false;
        }
        Link.serialNote=reason;
    }
    private static boolean adapter(UsbDevice d){
        return d!=null&&d.getVendorId()==0x10c4&&d.getProductId()==0xea60;
    }
    // Only a user-authorised, currently attached adapter can start the dashboard.
    // Never enter the bootloader or use the manual connect/disconnect toggle here.
    void attached(Intent intent){
        if(intent==null||!UsbManager.ACTION_USB_DEVICE_ATTACHED.equals(intent.getAction())||
            stopped||busy||manager==null||writing.get()||Wireless.active.get())return;
        final UsbDevice current;
        try{
            UsbDevice sent=intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
            if(!adapter(sent))return;
            java.util.HashMap<String,UsbDevice> devices=manager.getDeviceList();
            current=devices.get(sent.getDeviceName());
            if(!adapter(current)||current.getDeviceId()!=sent.getDeviceId()||!manager.hasPermission(current))return;
            for(UsbDevice d:devices.values()){
                if(adapter(d)&&d.getDeviceId()!=current.getDeviceId()){
                    Link.serialNote="Connect only one board at a time.";return;
                }
            }
        }catch(RuntimeException ignored){return;}
        BoardUsb old=Link.usb;
        if(old!=null&&old.device!=null&&old.device.equals(current)&&old.connection!=null&&
            SystemClock.elapsedRealtime()-Link.at<2000)return;
        busy=true;
        Link.serialNote="Checking the attached board…";
        Link.io.execute(()->{
            if(old!=null&&Link.usb==old)old.disconnect("Reconnecting USB…");
            if(stopped){busy=false;return;}
            device=current;serialMode=true;
            connectPort();
        });
    }
    void connectDashboard(){
        if(busy)return;
        if(Link.usb!=null){
            BoardUsb old=Link.usb;
            Link.io.execute(()->old.disconnect("Wi-Fi selected."));return;
        }
        serialMode=true;begin();
    }
    private void connectPort(){
        Link.io.execute(()->{
            String error=null;
            try{
                open();lines(false,false);pos=end=0;
                long deadline=SystemClock.elapsedRealtime()+4800;
                boolean found=false;
                while(SystemClock.elapsedRealtime()<deadline){
                    transmit("status\n".getBytes(StandardCharsets.US_ASCII));
                    long t=SystemClock.elapsedRealtime()+650;
                    try{
                        while(SystemClock.elapsedRealtime()<t){
                            String s=line(t);
                            if(s.startsWith("MASTER mac="))throw new IllegalStateException("Master connected. Use Radio → USB firmware update to flash it. Live USB controls use the rover.");
                            if(s.regionMatches(true,0,"ROVER mac=@ROVER@",0,27)){
                                if(!s.contains("build=6 "))throw new IllegalStateException("Update the rover to v6 using USB flash first.");
                                found=true;break;
                            }
                        }
                    }catch(IOException ignored){}
                    if(found)break;
                }
                if(!found||stopped)throw new IOException("Rover not detected. Check cable and retry.");
                String state=transact("state",null);
                if(stopped)throw new IOException("USB closed.");
                if(!new JSONObject(state).has("history"))throw new IOException("Invalid rover state");
                Link.usb=this;Link.latest=state;Link.at=SystemClock.elapsedRealtime();
                Link.serialNote="USB dashboard connected. Wi-Fi is optional.";
            }catch(Exception e){error=e.getMessage();disconnect(error);}
            finish(error);
        });
    }
    private volatile boolean busy=false;
    private static final AtomicBoolean writing=new AtomicBoolean();
    private final BroadcastReceiver permission=new BroadcastReceiver(){
        public void onReceive(Context c,Intent i){
            if(!ACCESS.equals(i.getAction()))return;
            unregister();
            if(device!=null&&manager.hasPermission(device))launch();
            else finish("USB permission was not granted. Retry when ready.");
        }
    };
    BoardUsb(Main m){host=m;manager=m.getSystemService(UsbManager.class);}
    boolean busy(){return busy;}
    void unregister(){
        if(registered){host.unregisterReceiver(permission);registered=false;}
    }
    public void progress(String message,int percent){
        if(serialMode)Link.serialNote=message;
        host.runOnUiThread(()->{
            if(!host.isDestroyed())host.view.evaluateJavascript("window.usbProgress && usbProgress("+JSONObject.quote(message)+","+percent+","+busy+")",null);
        });
    }
    void finish(String error){
        host.runOnUiThread(()->{
            busy=false;unregister();
            if(host.isDestroyed())return;
            host.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            if(error!=null)progress(error,0);
            else host.view.evaluateJavascript("if(window.usbProgress)document.getElementById('usbFlash').disabled=false",null);
        });
    }
    void flash(){
        if(busy)return;
        if(Link.usb!=null||Wireless.active.get()){host.notice("Disconnect USB dashboard and finish transfers first.");return;}
        serialMode=false;begin();
    }
    void begin(){
        if(busy)return;
        if(!serialMode&&Survey.current!=null){progress("Stop the GPS walk before flashing.",0);return;}
        if(manager==null){progress("This phone has no USB host service.",0);return;}
        device=null;
        for(UsbDevice d:manager.getDeviceList().values()){
            if(!adapter(d))continue;
            if(device!=null){progress("Connect only one board at a time.",0);return;}
            device=d;
        }
        if(device==null){progress("No CP210x board detected. Check USB host mode, OTG adapter and data cable.",0);return;}
        if(serialMode){request();return;}
        busy=true;
        new AlertDialog.Builder(host).setTitle("Identify connected ESP32?")
            .setMessage("This resets the connected board. Download any unsaved rover walk first. Keep the antenna connected. You can review the board identity before writing.")
            .setOnCancelListener(dialog->busy=false)
            .setNegativeButton("Cancel",(dialog,which)->busy=false)
            .setPositiveButton("Identify",(dialog,which)->{busy=false;request();}).show();
    }
    private void request(){
        if(busy)return;
        busy=true;progress("Requesting access to USB…",0);
        try{
            if(manager.hasPermission(device)){launch();return;}
            IntentFilter f=new IntentFilter(ACCESS);
            if(Build.VERSION.SDK_INT>=33)host.registerReceiver(permission,f,Context.RECEIVER_NOT_EXPORTED);
            else host.registerReceiver(permission,f);
            registered=true;
            Intent intent=new Intent(ACCESS).setPackage(host.getPackageName());
            manager.requestPermission(device,PendingIntent.getBroadcast(host,0,intent,PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT));
        }catch(Exception e){finish("USB permission failed. Reconnect and retry.");}
    }
    private byte[] asset(String name)throws IOException{
        try(InputStream in=host.getAssets().open(name);ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[8192];int n;
            while((n=in.read(buf))!=-1)out.write(buf,0,n);
            return out.toByteArray();
        }
    }
    private void launch(){
        if(serialMode){connectPort();return;}
        if(!writing.compareAndSet(false,true)){finish("A USB update is already running.");return;}
        host.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(()->{
            String error=null;
            try{
                open();
                new RomFlasher(this).run(asset("range.bin"),new String(asset("range.sha256"),StandardCharsets.US_ASCII).trim());
            }catch(Exception e){error="Update stopped. "+e.getMessage()+" Reconnect and retry if needed.";}
            finally{
                if(connection!=null){
                    try{if(uart!=null)connection.releaseInterface(uart);}catch(Exception ignored){}
                    connection.close();connection=null;
                }
                writing.set(false);finish(error);
            }
        },"RangePair USB").start();
    }
    private void open()throws Exception{
        connection=manager.openDevice(device);
        if(connection==null)throw new IOException("Cannot open USB.");
        uart=null;input=output=null;
        for(int i=0;i<device.getInterfaceCount();i++){
            UsbInterface possible=device.getInterface(i);
            UsbEndpoint in=null,out=null;
            for(int j=0;j<possible.getEndpointCount();j++){
                UsbEndpoint ep=possible.getEndpoint(j);
                if(ep.getType()!=UsbConstants.USB_ENDPOINT_XFER_BULK)continue;
                if(ep.getDirection()==UsbConstants.USB_DIR_IN)in=ep;else out=ep;
            }
            if(in!=null&&out!=null){uart=possible;input=in;output=out;break;}
        }
        if(uart==null||!connection.claimInterface(uart,true))throw new IOException("USB serial port is busy.");
        // CP210x vendor requests. Host to interface, no flow control, 115200 8N1.
        control(0,1,null);control(0x1e,0,new byte[]{0,(byte)0xc2,1,0});
        control(3,0x800,null);
        control(0x13,0,new byte[]{1,0,0,0,64,0,0,0,0,0,0,0,0,0,0,0});
        control(0x12,15,null);
    }
    private void control(int request,int value,byte[] data)throws IOException{
        int n=data==null?0:data.length;
        if(connection.controlTransfer(0x41,request,value,uart.getId(),data,n,1500)!=n)
            throw new IOException("CP210x USB control failed ("+request+").");
    }
    public void lines(boolean dtr,boolean rts)throws Exception{
        control(7,0x300|(dtr?1:0)|(rts?2:0),null);
    }
    public void transmit(byte[] b)throws Exception{
        int offset=0;
        while(offset<b.length){
            int count=connection.bulkTransfer(output,b,offset,b.length-offset,3000);
            if(count<=0)throw new IOException("USB write failed.");
            offset+=count;
        }
    }
    public int receive(byte[] b,int timeout){
        return connection.bulkTransfer(input,b,b.length,timeout);
    }
    public boolean confirm(String role,String mac)throws Exception{
        CountDownLatch gate=new CountDownLatch(1);
        AtomicBoolean approved=new AtomicBoolean();
        host.runOnUiThread(()->{
            if(host.isDestroyed()||host.isFinishing()){gate.countDown();return;}
            AlertDialog dlg=new AlertDialog.Builder(host).setTitle("Flash "+role+"?")
                .setMessage(role+"   "+mac+"\n\nInstall bundled RangePair v6.10 firmware? Saved radio settings are kept. Stay in this app and keep the USB cable connected for about two minutes.")
                .setNegativeButton("Cancel",null)
                .setPositiveButton("Flash "+role,(dialog,which)->approved.set(true))
                .setOnDismissListener(dialog->gate.countDown()).show();
            host.view.postDelayed(()->{if(dlg.isShowing())dlg.dismiss();},60000);
        });
        return gate.await(65,TimeUnit.SECONDS)&&approved.get()&&Survey.current==null;
    }
}
