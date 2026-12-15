package uk.rangepair.field;

import android.Manifest;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.BitmapFactory;
import android.location.*;
import android.net.Uri;
import android.os.*;
import android.webkit.WebResourceResponse;
import java.io.*;
import java.util.*;
import org.json.*;

// Only the elected document is copied. The WebView never receives a file or content URI.
final class PhotoMaps implements LocationListener {
    static final int PICK=50, PERMISSION=51;
    private final Main host;
    private final SharedPreferences prefs;
    private final File folder;
    private final LocationManager gps;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private boolean locating;
    private final Runnable timeout=()->{if(locating){stop();send("PhotoMaps.fix(null)");}};
    PhotoMaps(Main host){
        this.host=host;
        prefs=host.getSharedPreferences("photoMaps",Context.MODE_PRIVATE);
        folder=new File(host.getFilesDir(),"photos");
        folder.mkdirs();
        gps=host.getSystemService(LocationManager.class);
    }
    private boolean valid(String id){return id!=null&&id.matches("[0-9a-f]{32}\\.(jpg|png|webp)");}
    private void send(String js){
        host.runOnUiThread(()->{if(!host.isDestroyed())host.view.evaluateJavascript(js,null);});
    }
    void pick(){
        host.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE).setType("image/*")
            .putExtra(Intent.EXTRA_MIME_TYPES,new String[]{"image/jpeg","image/png","image/webp"}),PICK);
    }
    void read(Uri uri){
        File tmp=null;
        try{
            tmp=File.createTempFile("photo",".tmp",folder);
            try(InputStream in=host.getContentResolver().openInputStream(uri);
                    OutputStream out=new BufferedOutputStream(new FileOutputStream(tmp))){
                byte[] b=new byte[32768];int n,total=0;
                while((n=in.read(b))!=-1){
                    total+=n;
                    if(total>48*1024*1024)throw new IOException();
                    out.write(b,0,n);
                }
            }
            BitmapFactory.Options o=new BitmapFactory.Options();
            o.inJustDecodeBounds=true;
            BitmapFactory.decodeFile(tmp.getPath(),o);
            String ext="image/jpeg".equals(o.outMimeType)?"jpg":"image/png".equals(o.outMimeType)?"png":
                       "image/webp".equals(o.outMimeType)?"webp":null;
            if(ext==null||o.outWidth<2||o.outHeight<2||o.outWidth>16384||o.outHeight>16384||
                    (long)o.outWidth*o.outHeight>32000000)throw new IOException();
            String id=UUID.randomUUID().toString().replace("-","")+"."+ext;
            File dst=new File(folder,id);
            if(!tmp.renameTo(dst))throw new IOException();
            if(!save(id,"{}")){dst.delete();throw new IOException();}
            send("PhotoMaps.open("+JSONObject.quote(id)+")");
        }catch(Exception e){host.notice("Choose a still JPG, PNG or WebP up to 32 megapixels and 48 MB.");}
        finally{if(tmp!=null&&tmp.exists())tmp.delete();}
    }
    WebResourceResponse image(String id)throws IOException{
        if(!valid(id)||!prefs.contains(id))return null;
        return new WebResourceResponse(id.endsWith(".jpg")?"image/jpeg":id.endsWith(".png")?"image/png":"image/webp",
                null,new FileInputStream(new File(folder,id)));
    }
    String list(){
        JSONObject all=new JSONObject();
        for(String id:prefs.getAll().keySet())try{
            if(valid(id)&&new File(folder,id).isFile())all.put(id,new JSONObject(prefs.getString(id,"{}")));
        }catch(Exception ignored){}
        return all.toString();
    }
    boolean save(String id,String data){
        if(!valid(id)||!new File(folder,id).isFile()||data==null||data.length()>4096)return false;
        try{new JSONObject(data);}catch(Exception e){return false;}
        return prefs.edit().putString(id,data).commit();
    }
    boolean remove(String id){
        if(!valid(id))return false;
        File f=new File(folder,id);
        if(f.exists()&&!f.delete())return false;
        return prefs.edit().remove(id).commit();
    }
    String selected(){return prefs.getString("selected","");}
    void select(String id){
        if(valid(id)||"overview".equals(id)||"tiles".equals(id))prefs.edit().putString("selected",id).apply();
    }
    void start(){
        stop();
        if(host.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            host.requestPermissions(new String[]{Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION},PERMISSION);
            return;
        }
        try{
            if(!gps.isProviderEnabled(LocationManager.GPS_PROVIDER))throw new IOException();
            locating=true;
            gps.requestLocationUpdates(LocationManager.GPS_PROVIDER,500,0f,this);
            ui.postDelayed(timeout,60000);
        }catch(Exception e){stop();send("PhotoMaps.fix(null)");host.notice("Enable location to use GPS.");}
    }
    void stop(){
        ui.removeCallbacks(timeout);
        if(locating){locating=false;gps.removeUpdates(this);}
    }
    void paused(){
        if(locating){stop();send("PhotoMaps.fix(null)");}
    }
    public void onLocationChanged(Location l){
        if(!locating||!l.hasAccuracy()||SystemClock.elapsedRealtime()-l.getElapsedRealtimeNanos()/1000000L>3000)return;
        send("PhotoMaps.fix(["+l.getLatitude()+","+l.getLongitude()+","+l.getAccuracy()+"])");
    }
    public void onStatusChanged(String p,int s,Bundle b){}
    public void onProviderEnabled(String p){}
    public void onProviderDisabled(String p){paused();}
}
