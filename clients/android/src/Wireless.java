package uk.rangepair.field;
import java.net.*;
import java.io.*;
import java.util.*;
import android.net.Network;
import android.os.SystemClock;
import org.json.JSONObject;
import java.util.concurrent.atomic.AtomicBoolean;

final class Wireless {
    static final AtomicBoolean active=new AtomicBoolean();
    static volatile String note="";
    static volatile int percent=0;
    static volatile long resultAt;
    static volatile int kbps;
    static volatile String protocol="";
    static void upload(Main host,int target,byte[] pkg){
        if(target<1||target>3||Survey.current!=null||!active.compareAndSet(false,true))return;
        new Thread(()->{
            HttpURLConnection c=null;
            percent=0;note="Connecting to the rover…";
            try{
                Network n=Link.wifi();
                c=DashboardTls.open(n,"update");
                c.setInstanceFollowRedirects(false);c.setConnectTimeout(4500);c.setReadTimeout(45000);
                c.setRequestMethod("POST");c.setDoOutput(true);c.setUseCaches(false);
                c.setRequestProperty("X-RangePair","1");c.setRequestProperty("X-Target",""+target);
                c.setRequestProperty("Content-Type","application/octet-stream");
                byte[] signature=pkg==null?read(host,"range.sig"):Arrays.copyOf(pkg,108);
                byte[] image=pkg==null?read(host,"range.bin"):Arrays.copyOfRange(pkg,108,pkg.length);
                if(signature.length!=108)throw new IOException("Invalid release file");
                c.setFixedLengthStreamingMode(signature.length+image.length);
                try(OutputStream stream=c.getOutputStream()){
                    stream.write(signature);
                    for(int i=0;i<image.length;i+=8192){
                        int count=Math.min(8192,image.length-i);
                        stream.write(image,i,count);
                        percent=(i+count)*100/image.length;note="Sending to rover · "+percent+"%";
                    }
                }
                note="Verifying the firmware image…";
                if(c.getResponseCode()!=200)throw new IOException("Rover rejected update. Check both versions, encryption and signal.");
                note="Upload verified. Check radio progress and reconnect after reboot.";
            }catch(Exception ex){note="Update request failed. "+ex.getMessage();}
            finally{if(c!=null)c.disconnect();active.set(false);}
        },"RangePair upload").start();
    }
    private static byte[] read(Main a,String file)throws IOException{
        try(InputStream in=a.getAssets().open(file);ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] b=new byte[8192];int n;
            while((n=in.read(b))!=-1)out.write(b,0,n);
            return out.toByteArray();
        }
    }
    private static void report(String type,int bytes,long start){
        long now=SystemClock.elapsedRealtime();
        protocol=type;kbps=(int)Math.round(8.0*bytes/Math.max(1,now-start));
        resultAt=now;
    }
    static volatile String roverIP="",masterIP="";
    static volatile long checkedAt;
    static long probeAge(){
        long at=checkedAt;
        return at==0?-1:(SystemClock.elapsedRealtime()-at)/1000;
    }
    private static String failure(Exception ex){
        if(ex instanceof javax.net.ssl.SSLException)return "TLS failed. Check the pair and firmware version.";
        if(ex instanceof SocketTimeoutException)return "Timed out";
        if(ex instanceof ConnectException)return "Connection failed";
        if(ex instanceof NoRouteToHostException)return "No route";
        if(ex instanceof EOFException)return "Incomplete reply";
        if(ex instanceof org.json.JSONException)return "Invalid rover data";
        if(ex.getMessage()!=null&&ex.getMessage().startsWith("HTTP "))return ex.getMessage();
        if("Unexpected HTTP response".equals(ex.getMessage())||"Echo mismatch".equals(ex.getMessage()))return ex.getMessage();
        return "No valid reply";
    }
    static void checkIPs(){
        if(!active.compareAndSet(false,true))return;
        checkedAt=0;roverIP="Checking network…";masterIP="Waiting for rover";percent=0;note="";
        new Thread(()->{
            Network net=null;
            boolean local=false;
            try{
                net=Link.wifi();
                JSONObject state=null;
                for(int i=0;i<2;i++){
                    try{
                        long start=SystemClock.elapsedRealtime();
                        state=new JSONObject(Link.http(net,"state",null));
                        if(!state.has("history")||!state.has("ch")||!state.has("boot"))
                            throw new IOException("Unexpected HTTP response");
                        roverIP="HTTPS OK · "+(SystemClock.elapsedRealtime()-start)+" ms"+(i==1?" on retry":"");
                        local=true;break;
                    }catch(IOException ex){
                        if(i==1)throw ex;
                        roverIP="Retrying HTTPS…";Thread.sleep(300);
                    }
                }
                if(state.optInt("tunnel",0)!=1){
                    masterIP=state.optInt("fw",0)<6?"Requires v6 on both boards":"Tunnel off · Start it to test";
                    return;
                }
                masterIP="Checking TCP echo…";
                long start=SystemClock.elapsedRealtime();
                try(Socket sock=net.getSocketFactory().createSocket()){
                    sock.connect(new InetSocketAddress("192.168.5.1",5090),4500);
                    sock.setSoTimeout(3500);
                    byte[] token=new byte[32],reply=new byte[32];
                    new Random().nextBytes(token);
                    sock.getOutputStream().write(token);
                    new DataInputStream(sock.getInputStream()).readFully(reply);
                    if(!Arrays.equals(token,reply))throw new IOException("Echo mismatch");
                }
                masterIP="TCP echo OK · "+(SystemClock.elapsedRealtime()-start)+" ms";
            }catch(Exception ex){
                if(local)masterIP="TCP · "+failure(ex);
                else{
                    roverIP=net==null?"Use rover Wi-Fi or USB Ethernet":failure(ex)+" · Check rover";
                    masterIP="Skipped · Rover unavailable";
                }
            }finally{checkedAt=SystemClock.elapsedRealtime();active.set(false);}
        },"RangePair IP check").start();
    }
    static void echo(boolean udp){
        if(!active.compareAndSet(false,true))return;
        new Thread(()->{
            percent=0;String type=udp?"UDP":"TCP";note="Testing "+type+" through the tunnel…";
            try{
                Network net=Link.wifi();
                InetSocketAddress end=new InetSocketAddress("192.168.5.1",5090);
                byte[] tx=new byte[480],rx=new byte[480];
                new Random().nextBytes(tx);
                int bytes=0;
                long start=SystemClock.elapsedRealtime();
                if(!udp){
                    try(Socket sock=net.getSocketFactory().createSocket()){
                        sock.connect(end,4500);sock.setSoTimeout(3500);sock.setTcpNoDelay(true);
                        DataInputStream in=new DataInputStream(sock.getInputStream());
                        start=SystemClock.elapsedRealtime();
                        do{
                            tx[0]++;sock.getOutputStream().write(tx);in.readFully(rx);
                            if(!Arrays.equals(tx,rx))throw new IOException("Unexpected reply");
                            bytes+=rx.length;
                            if(SystemClock.elapsedRealtime()-start>=800)report(type,bytes,start);
                        }while(SystemClock.elapsedRealtime()-start<5000);
                    }
                }else{
                    try(DatagramSocket sock=new DatagramSocket()){
                        net.bindSocket(sock);sock.connect(end);sock.setSoTimeout(1250);
                        DatagramPacket send=new DatagramPacket(tx,tx.length,end);
                        start=SystemClock.elapsedRealtime();
                        do{
                            tx[0]++;sock.send(send);
                            DatagramPacket reply=new DatagramPacket(rx,rx.length);
                            try{sock.receive(reply);}catch(SocketTimeoutException ex){continue;}
                            if(reply.getLength()!=rx.length||!Arrays.equals(tx,rx))continue;
                            bytes+=rx.length;
                            if(SystemClock.elapsedRealtime()-start>=800)report(type,bytes,start);
                        }while(SystemClock.elapsedRealtime()-start<5000);
                    }
                }
                if(bytes==0)throw new IOException("No packets returned");
                kbps=(int)Math.round(8.0*bytes/Math.max(1,SystemClock.elapsedRealtime()-start));
                protocol=type;resultAt=SystemClock.elapsedRealtime();
                note=type+" echo · "+kbps+" kbps returned · "+bytes+" bytes verified";
            }catch(Exception e){note="Echo test failed · "+("Join @SSID@".equals(e.getMessage())?"Use rover Wi-Fi or USB Ethernet":failure(e));}
            finally{active.set(false);}
        },"RangePair echo").start();
    }
}
