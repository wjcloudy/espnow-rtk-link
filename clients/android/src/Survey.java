package uk.rangepair.field;

import android.app.*;
import android.os.*;
import android.content.*;
import android.location.*;
import java.io.*;
import java.util.*;
import org.json.*;

public class Survey extends Service implements LocationListener {
    static volatile Survey current;
    static volatile String error="";
    static volatile Location fix;
    private final ArrayDeque<Location> fixes=new ArrayDeque<>();
    private LocationManager gps;
    private PowerManager.WakeLock awake;
    private long since,boot=-1,lastStamp=-1,lastGap=0;
    private File log;
    MasterPoint master;
    static MasterPoint saved(Context c){
        return MasterPoint.parse(c.getSharedPreferences("radioSite",MODE_PRIVATE).getString("master",""));
    }
    static File folder(Context c){File f=new File(c.getFilesDir(),"walks");f.mkdirs();return f;}
    static String[] files(Context c){
        String[] names=folder(c).list((dir,s)->s.matches("walk-[0-9]+\\.csv"));
        if(names==null)return new String[0];
        Arrays.sort(names,Collections.reverseOrder());return names;
    }
    public IBinder onBind(Intent i){return null;}
    @Override public int onStartCommand(Intent intent,int flags,int startId){
        if(intent!=null&&"stop".equals(intent.getAction())){finish();return START_NOT_STICKY;}
        if(current!=null)return START_NOT_STICKY;
        try{
            Link.init(this);
            NotificationManager nm=getSystemService(NotificationManager.class);
            nm.createNotificationChannel(new NotificationChannel("gps","Range walk",NotificationManager.IMPORTANCE_LOW));
            PendingIntent open=PendingIntent.getActivity(this,0,new Intent(this,Main.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP),PendingIntent.FLAG_IMMUTABLE);
            PendingIntent stop=PendingIntent.getService(this,1,new Intent(this,Survey.class).setAction("stop"),PendingIntent.FLAG_IMMUTABLE);
            Notification n=new Notification.Builder(this,"gps").setSmallIcon(getApplicationInfo().icon)
                .setContentTitle("RangePair • recording GPS walk").setContentText("Tap to see the map. Your log stays on this phone.")
                .setContentIntent(open).setOngoing(true).addAction(new Notification.Action.Builder(null,"Stop",stop).build()).build();
            startForeground(41,n);
            gps=getSystemService(LocationManager.class);
            if(!gps.isProviderEnabled(LocationManager.GPS_PROVIDER))throw new IOException("Enable phone location and try again.");
            error="";fix=null;
            master=saved(this);
            since=SystemClock.elapsedRealtime();
            log=new File(folder(this),"walk-"+System.currentTimeMillis()+".csv");
            try(FileWriter f=new FileWriter(log)){
                f.write("utc_ms,latitude,longitude,accuracy_m,down_dbm,up_dbm,rtt_us,sequence,channel,rate,power_cap_dbm,missing_before,fix_age_ms,event"+MasterPoint.COLUMNS+",espnow_encrypted,echo_protocol,echo_kbps,wifi_max_mbps\n");
            }
            gps.requestLocationUpdates(LocationManager.GPS_PROVIDER,500,0f,this);
            awake=getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK,"RangePair:survey");
            awake.acquire(4*60*60*1000L);
            current=this;
        }catch(Exception e){error="Cannot start GPS. "+e.getMessage();finish();}
        return START_NOT_STICKY;
    }
    private void finish(){stopForeground(true);stopSelf();}
    @Override public synchronized void onDestroy(){
        current=null;
        if(gps!=null)gps.removeUpdates(this);
        if(awake!=null&&awake.isHeld())awake.release();
        fix=null;super.onDestroy();
    }
    @Override public synchronized void onLocationChanged(Location l){
        if(!l.hasAccuracy())return;
        fix=l;fixes.addLast(l);
        while(fixes.size()>100)fixes.removeFirst();
    }
    public void onStatusChanged(String p,int s,Bundle b){}
    public void onProviderEnabled(String p){}
    public void onProviderDisabled(String p){fix=null;}
    static final String[] modes={"1m","6m","18m","lr500","lr250","wifi"};
    static final int[] caps={2,11,15,18};
    synchronized void accept(JSONObject state,long now)throws Exception{
        if(current!=this)return;
        if(boot!=state.getLong("boot")){boot=state.getLong("boot");lastStamp=-1;}
        JSONArray trail=state.getJSONArray("history");
        long ms=state.getLong("ms");
        try(FileWriter f=new FileWriter(log,true)){
            for(int i=0;i<trail.length();i++){
                JSONArray row=trail.getJSONArray(i);
                if(row.length()<9)continue;
                long t=row.getLong(5);
                // ESP millis() wraps after about 49.7 days.
                if(lastStamp>=0&&(int)(t-lastStamp)<=0)continue;
                lastStamp=t;
                long when=now-((ms-t)&0xffffffffL)-50;
                if(when<since||when>now)continue;
                int us=row.getInt(2);
                write(f,when,row.getInt(0),row.getInt(1),us,row.getLong(4),row.getInt(8),row.getInt(6),row.getInt(7),
                    row.getLong(3),us==0?"no_confirm":"confirmed",row.optInt(9,-1),row.optInt(10,state.optInt("wifiMax",-1)));
            }
            // No signal is not a made-up RSSI. Mark a gap only while the
            // local hotspot is still reporting and a speed test isn't running.
            if(state.optInt("busy")==0&&((ms-lastStamp)&0xffffffffL)>Math.max(2300,2.5*state.getInt("interval"))&&now-lastGap>1000){
                lastGap=now;write(f,now,0,0,0,0,state.getInt("ch"),state.optInt("wifiLink")==1?5:state.getInt("mode"),state.getInt("power"),0,"no_ping",state.optInt("enc",-1),state.optInt("wifiMax",-1));
            }
        }catch(IOException e){error="Storage error. Recording stopped.";stopSelf();}
    }
    void write(Writer out,long when,int down,int up,int us,long seq,int channel,int rate,int power,long gaps,String kind,int encryption,int maximum)throws IOException{
        Location nearest=null;long age=Long.MAX_VALUE;
        for(Location l:fixes){
            long diff=Math.abs(l.getElapsedRealtimeNanos()/1000000L-when);
            if(diff<age){nearest=l;age=diff;}
        }
        long stamp=System.currentTimeMillis()-(SystemClock.elapsedRealtime()-when);
        String pos=",,";
        boolean valid=nearest!=null&&age<=3000;
        if(valid){
            pos=nearest.getLatitude()+","+nearest.getLongitude()+","+nearest.getAccuracy();
        }
        if(rate<0||rate>=modes.length||power<0||power>=caps.length)return;
        long elapsed=Wireless.resultAt;
        boolean measured=elapsed>since&&when>=elapsed-1200&&when<=elapsed+1100;
        out.write(stamp+","+pos+","+(down==0?"":down)+","+(up==0?"":up)+","+us+","+seq+","+channel+","+
            modes[rate]+","+caps[power]+","+gaps+","+(nearest==null?"":age)+","+kind+
            MasterPoint.columns(master,valid,valid?nearest.getLatitude():0,valid?nearest.getLongitude():0)+","+(encryption<0?"":Integer.toString(encryption))+","+(measured?Wireless.protocol+","+Wireless.kbps:",")+","+
            (rate!=5||maximum<0?"":maximum==0?"auto":Integer.toString(maximum))+"\n");
    }
}
