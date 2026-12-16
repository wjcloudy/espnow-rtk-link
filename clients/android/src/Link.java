package uk.rangepair.field;

import android.content.*;
import android.net.*;
import android.os.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.*;
import org.json.*;

// Choose the hotspot's Wi-Fi network even when Android routes internet
// traffic over cellular. GPS positions and survey files never go to the radio.
final class Link {
    static volatile BoardUsb usb;
    static volatile String serialNote="Connect the rover by USB, or use the hotspot.";
    static volatile String latest="";
    static volatile long at=0;
    static volatile boolean visible;
    static Context ctx;
    static final ScheduledExecutorService io=Executors.newSingleThreadScheduledExecutor();
    static synchronized void init(Context c){
        if(ctx!=null)return;
        ctx=c.getApplicationContext();
        io.scheduleWithFixedDelay(()->{
            if(!visible && Survey.current==null)return;
            try{
                long start=SystemClock.elapsedRealtime();
                String s=fetch("state",null);
                long end=SystemClock.elapsedRealtime();
                JSONObject data=new JSONObject(s);
                if(!data.has("history")||!data.has("boot")||!data.has("ch"))return;
                latest=s;at=end;
                Survey survey=Survey.current;
                if(survey!=null)survey.accept(data,(start+end)/2);
            }catch(Exception ignored){}
        },0,450,TimeUnit.MILLISECONDS);
    }
    static String fetch(String path,String body)throws IOException{
        BoardUsb board=usb;
        if(board!=null){
            try{return board.transact(path,body);}
            catch(IOException ex){
                if(path.equals("state"))board.disconnect("Serial disconnected. Checking Ethernet and Wi-Fi.");
                throw ex;
            }
        }
        return http(path,body);
    }
    static String networkName(){
        try{
            NetworkCapabilities caps=ctx.getSystemService(ConnectivityManager.class).getNetworkCapabilities(wifi());
            if(caps!=null)return caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)?"USB Ethernet":"Wi-Fi";
        }catch(Exception ignored){}
        return "";
    }
    static Network wifi()throws IOException{
        ConnectivityManager cm=(ConnectivityManager)ctx.getSystemService(Context.CONNECTIVITY_SERVICE);
        Network net=null;
        for(Network n:cm.getAllNetworks()){
            NetworkCapabilities caps=cm.getNetworkCapabilities(n);
            if(caps==null)continue;
            boolean ethernet=caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET);
            if(!ethernet&&!caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI))continue;
            LinkProperties lp=cm.getLinkProperties(n);
            if(lp!=null)for(LinkAddress ip:lp.getLinkAddresses()){
                if(ip.getAddress().getHostAddress().startsWith("192.168.4.")){
                    // Isolated USB Ethernet deliberately supplies no default
                    // gateway. The pinned rover HTTPS service is on-link.
                    boolean local=ethernet&&ip.getPrefixLength()==24;
                    for(android.net.RouteInfo route:lp.getRoutes()){
                        if(route.getGateway()!=null&&"192.168.4.1".equals(route.getGateway().getHostAddress()))local=true;
                    }
                    if(!local)continue;
                    if(net!=null&&!net.equals(n))throw new IOException("Disconnect the other network using the rover subnet.");
                    net=n;
                }
            }
        }
        if(net==null)throw new IOException("Connect rover USB Ethernet or join @SSID@");
        return net;
    }
    static String http(String path,String body)throws IOException{
        return http(wifi(),path,body);
    }
    // Serialize a diagnostic /state request with normal dashboard polling.
    // Keep the slower master echo off this lock so logging can continue.
    static final Object roverHttp=new Object();
    static String http(Network net,String path,String body)throws IOException{
        synchronized(roverHttp){return request(net,path,body);}
    }
    private static String request(Network net,String path,String body)throws IOException{
        HttpURLConnection c=DashboardTls.open(net,path);
        c.setConnectTimeout(4500);c.setReadTimeout(6500);c.setInstanceFollowRedirects(false);
        c.setUseCaches(false);
        try{
            if(body!=null){
                c.setRequestMethod("POST");c.setRequestProperty("X-RangePair","1");c.setDoOutput(true);
                try(OutputStream out=c.getOutputStream()){out.write(body.getBytes(StandardCharsets.US_ASCII));}
            }
            int code=c.getResponseCode();if(code!=200)throw new IOException("HTTP "+code);
            try(InputStream in=c.getInputStream();ByteArrayOutputStream bytes=new ByteArrayOutputStream()){
                byte[] buf=new byte[4096];int n;
                while((n=in.read(buf))!=-1){if(bytes.size()+n>150000)throw new IOException("Invalid response");bytes.write(buf,0,n);}
                return bytes.toString("UTF-8");
            }
        }finally{c.disconnect();}
    }
}
