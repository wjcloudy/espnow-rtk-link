package uk.rangepair.field;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.database.*;
import android.database.sqlite.*;
import android.location.Location;
import android.net.Uri;
import android.os.*;
import android.webkit.*;
import android.widget.Toast;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import org.json.*;

public class Main extends Activity {
    WebView view;
    PhotoMaps photos;
    Satellite satellite;
    BoardUsb usb;
    static final String ORIGIN="https://field.rangepair.invalid/";
    SQLiteDatabase tiles;
    volatile String tileInfo="";
    String exportName;
    static final int PERMISSION=20,IMPORT=21,EXPORT=22,UPDATE=23;
    int destination;
    void notice(String s){runOnUiThread(()->Toast.makeText(this,s,Toast.LENGTH_LONG).show());}
    @Override public void onCreate(Bundle bundle){
        super.onCreate(bundle);Link.init(this);photos=new PhotoMaps(this);satellite=new Satellite(this);usb=new BoardUsb(this);
        if(new File(getFilesDir(),"sat.db").exists())try{openTiles();}catch(Exception e){notice("Import your satellite pack again.");}
        view=new WebView(this);setContentView(view);
        view.setKeepScreenOn(getSharedPreferences("display",MODE_PRIVATE).getBoolean("awake",false));
        WebSettings w=view.getSettings();w.setJavaScriptEnabled(true);w.setDomStorageEnabled(true);
        w.setAllowContentAccess(false);w.setAllowFileAccess(false);
        w.setCacheMode(WebSettings.LOAD_NO_CACHE);w.setGeolocationEnabled(false);
        view.setWebChromeClient(new WebChromeClient());
        view.addJavascriptInterface(new Bridge(),"Phone");
        view.setWebViewClient(new WebViewClient(){
            public boolean shouldOverrideUrlLoading(WebView w,WebResourceRequest r){return !r.getUrl().toString().startsWith(ORIGIN+"index.html#");}
            public WebResourceResponse shouldInterceptRequest(WebView w,WebResourceRequest r){
                String u=r.getUrl().toString();
                try{
                    if(u.startsWith(ORIGIN)){
                        String name=r.getUrl().getPath().substring(1);
                        if(name.matches("index\\.html|map\\.js|align\\.js|station\\.js|map\\.css|pages\\.js|pages\\.css|overview\\.png")){
                            String type=name.endsWith("html")?"text/html":name.endsWith("js")?"application/javascript":name.endsWith("css")?"text/css":"image/png";
                            return new WebResourceResponse(type,name.endsWith("png")?null:"UTF-8",getAssets().open(name));
                        }
                        if(name.startsWith("gm/")&&"GET".equals(r.getMethod()))return satellite.read(r.getUrl());
                        if(name.startsWith("photo/")){
                            WebResourceResponse img=photos.image(name.substring(6));
                            if(img!=null)return img;
                        }
                        if(name.matches("t/[0-9]+/[0-9]+/[0-9]+")){
                            String[] parts=name.split("/");
                            byte[] b=readTile(Integer.parseInt(parts[1]),Integer.parseInt(parts[2]),Integer.parseInt(parts[3]));
                            if(b!=null)return new WebResourceResponse(b[0]==(byte)0xff?"image/jpeg":b[0]==(byte)0x89?"image/png":"image/webp",null,new ByteArrayInputStream(b));
                        }
                    }
                }catch(Exception ignored){}
                return new WebResourceResponse("text/plain","UTF-8",404,"Local only",null,new ByteArrayInputStream(new byte[0]));
            }
        });
        view.loadUrl(ORIGIN+"index.html");
        if(bundle==null)usb.attached(getIntent());
    }
    @Override protected void onNewIntent(Intent intent){
        super.onNewIntent(intent);
        usb.attached(intent);
    }
    protected void onResume(){super.onResume();Link.visible=true;}
    protected void onPause(){photos.paused();Link.visible=false;super.onPause();}
    protected void onDestroy(){usb.shutdown();photos.stop();view.destroy();synchronized(this){if(tiles!=null)tiles.close();}super.onDestroy();}
    @Override public void onBackPressed(){
        if(usb.busy()){notice("Keep the USB connection until the update finishes.");return;}
        view.evaluateJavascript("!!((window.PhotoMaps && PhotoMaps.back()) || (window.Station && Station.back()) || (window.Pages && Pages.back()))",v->{
            if(!"true".equals(v))moveTaskToBack(true);
        });
    }
    private void startGPS(){
        if(usb.busy()){notice("Wait for USB flashing to finish.");return;}
        if(Survey.current!=null)return;
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(Build.VERSION.SDK_INT>=33?new String[]{Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.POST_NOTIFICATIONS}:
                new String[]{Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION},PERMISSION);
        }else startForegroundService(new Intent(this,Survey.class));
    }
    public void onRequestPermissionsResult(int code,String[] names,int[] results){
        super.onRequestPermissionsResult(code,names,results);
        if(code==PhotoMaps.PERMISSION){
            if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED)photos.start();
            else view.evaluateJavascript("PhotoMaps.fix(null)",null);
        }
        if(code==PERMISSION){
            if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED)startGPS();
            else notice("Precise location is required for a GPS walk. Radio controls work without it.");
        }
    }
    synchronized byte[] readTile(int z,int x,int y){
        if(tiles==null||z>23||z<0)return null;
        try(Cursor c=tiles.rawQuery("SELECT tile_data FROM tiles WHERE zoom_level=? AND tile_column=? AND tile_row=? LIMIT 1",
            new String[]{""+z,""+x,""+((1<<z)-1-y)})){
            if(c.moveToFirst())return c.getBlob(0);
        }return null;
    }
    static String checkTiles(SQLiteDatabase db)throws Exception{
        try(Cursor c=db.rawQuery("SELECT min(zoom_level),max(zoom_level) FROM tiles",null)){
            if(!c.moveToFirst()||c.isNull(0)||c.getInt(0)<0||c.getInt(1)>23)throw new IOException("Tile zooms");
            String bounds="";
            try(Cursor b=db.rawQuery("SELECT value FROM metadata WHERE name='bounds' LIMIT 1",null)){
                if(b.moveToFirst()&&!b.isNull(0))bounds=b.getString(0);
            }
            try(Cursor b=db.rawQuery("SELECT tile_data FROM tiles LIMIT 1",null)){
                if(!b.moveToFirst())throw new IOException();
                byte[] d=b.getBlob(0);
                if(d.length<12 || !(d[0]==(byte)0xff||d[0]==(byte)0x89||d[0]=='R'))throw new IOException("Raster tiles only");
            }
            return new JSONObject().put("min",c.getInt(0)).put("max",c.getInt(1)).put("bounds",bounds).toString();
        }
    }
    synchronized void openTiles()throws Exception{
        if(tiles!=null)tiles.close();
        tiles=SQLiteDatabase.openDatabase(new File(getFilesDir(),"sat.db").getPath(),null,SQLiteDatabase.OPEN_READONLY);
        tileInfo=checkTiles(tiles);
    }
    private final Object importLock=new Object();
    void importMap(Uri uri){
        synchronized(importLock){importOneMap(uri);}
    }
    private void importOneMap(Uri uri){
        File f=new File(getFilesDir(),"import.tmp");
        try{
            try(InputStream in=getContentResolver().openInputStream(uri);OutputStream out=new FileOutputStream(f)){copy(in,out);}
            try(SQLiteDatabase db=SQLiteDatabase.openDatabase(f.getPath(),null,SQLiteDatabase.OPEN_READONLY)){checkTiles(db);}
            synchronized(this){
                if(tiles!=null)tiles.close();
                tiles=null;
                File target=new File(getFilesDir(),"sat.db");
                if(!f.renameTo(target)){
                    if(target.exists())openTiles();
                    throw new IOException();
                }
                openTiles();
            }
            runOnUiThread(()->view.evaluateJavascript("packChanged()",null));
            notice("Satellite pack loaded");
        }catch(Exception e){notice("Import failed. Select a raster MBTiles file with TMS rows.");}
        finally{if(f.exists())f.delete();}
    }
    void copy(InputStream in,OutputStream out)throws Exception{
        byte[] buf=new byte[65536];int n;
        while((n=in.read(buf))>=0)out.write(buf,0,n);
    }
    @Override protected void onActivityResult(int what,int result,Intent data){
        super.onActivityResult(what,result,data);
        if(result!=RESULT_OK||data==null||data.getData()==null)return;
        Uri uri=data.getData();
        if(what==UPDATE && destination>=1 && destination<=3){
            final int target=destination;destination=0;
            new Thread(()->{
                try(InputStream in=getContentResolver().openInputStream(uri)){
                    ByteArrayOutputStream out=new ByteArrayOutputStream();
                    byte[] buf=new byte[8192];int n;
                    while((n=in.read(buf))!=-1){
                        if(out.size()+n>("s3-n16r8".equals("@APP_TARGET@")?0x640000:0x140000)+108)throw new IOException();
                        out.write(buf,0,n);
                    }
                    byte[] pkg=out.toByteArray();
                    java.nio.ByteBuffer h=java.nio.ByteBuffer.wrap(pkg).order(java.nio.ByteOrder.LITTLE_ENDIAN);
                    int v=h.getInt(4);
                    String magic=new String(pkg,0,4,StandardCharsets.US_ASCII);
                    if(pkg.length<1132||!magic.matches("RPO1|RPS3|R16W")||v<608||h.getInt(8)!=pkg.length-108)throw new IOException();
                    runOnUiThread(()->{
                        if(isFinishing()||isDestroyed()||usb.busy()||Wireless.active.get()||Survey.current!=null)return;
                        new AlertDialog.Builder(this).setTitle("Review update package")
                        .setMessage("Send v"+(v/100)+"."+(v%100)+" to "+(target==1?"the base over ESP-NOW":target==2?"the rover":"both boards")+"? The rover verifies the package before installation. Keep both boards powered.")
                        .setNegativeButton("Cancel",null)
                        .setPositiveButton("Send",(d,x)->Wireless.upload(this,target,pkg)).show();
                    });
                }catch(Exception ex){notice("Select a compatible .rpu file for this pair.");}
            }).start();
        }
        if(what==PhotoMaps.PICK)new Thread(()->photos.read(uri)).start();
        if(what==IMPORT)new Thread(()->importMap(uri)).start();
        if(what==EXPORT){
            String filename=exportName;
            new Thread(()->{
                try(OutputStream out=getContentResolver().openOutputStream(uri)){
                    if("rover.csv".equals(filename)||"base.csv".equals(filename)){
                        BoardUsb active=Link.usb;
                        if("base.csv".equals(filename)!=(active!=null&&active.base))throw new IOException("Board changed");
                        String csv=active==null?Link.http("walk.csv",null):active.transact("walk.csv",null);
                        if(!csv.startsWith("base.csv".equals(filename)?"base_ms,":"rover_ms,"))throw new IOException("Unexpected walk");
                        out.write(csv.getBytes(StandardCharsets.UTF_8));
                    }
                    else try(InputStream in=new FileInputStream(new File(Survey.folder(this),filename))){copy(in,out);}
                    notice("CSV exported");
                }catch(Exception e){notice("Export failed. Check connection or storage.");}
            }).start();
        }
    }
    final class Bridge{
        @JavascriptInterface public void satelliteInfo(int which){
            runOnUiThread(()->{
                String url=which==1?"https://policies.google.com/privacy":"https://www.google.com/help/terms_maps/";
                try{startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(url)));}
                catch(ActivityNotFoundException e){notice("Open "+url+" in a browser.");}
            });
        }
        @JavascriptInterface public void configureSatellite(){runOnUiThread(()->satellite.configure());}
        @JavascriptInterface public boolean satelliteReady(){return satellite.ready();}
        @JavascriptInterface public String satelliteError(){return satellite.error();}
        @JavascriptInterface public void installer(){
            runOnUiThread(()->{
                try{startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse("https://wjcloudy.github.io/espnow-rtk-link/#update")));}
                catch(ActivityNotFoundException e){notice("Open the RangePair installer in Chrome.");}
            });
        }
        @JavascriptInterface public void updateFile(int target){
            if(usb.busy()||target<1||target>3||Survey.current!=null||Wireless.active.get())return;
            runOnUiThread(()->{
                destination=target;
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),UPDATE);
            });
        }
        @JavascriptInterface public void wireless(int target){
            if(usb.busy()||target<1||target>3||Survey.current!=null)return;
            runOnUiThread(()->new AlertDialog.Builder(Main.this).setTitle("Wireless firmware update")
                .setMessage("Install v6.38 firmware on "+(target==1?"the master":target==2?"the rover":"both boards")+"? Export walks first. Keep both boards nearby and powered. Stay connected to the rover by Wi-Fi or USB Ethernet.")
                .setNegativeButton("Cancel",null)
                .setPositiveButton("Update",(d,w)->Wireless.upload(Main.this,target,null)).show());
        }
        @JavascriptInterface public void savePasswords(String web,String wifi){
            if(usb.busy()||Survey.current!=null){notice("Finish the walk or firmware update first.");return;}
            if(web==null||wifi==null||!web.matches("([ -~]{8,63})?")||
               !wifi.matches("([ -~]{8,63})?")||web.equals(wifi))return;
            Link.io.execute(()->{
                try{
                    if(!"Saved".equals(Link.http("access",web+"\n"+wifi)))throw new IOException();
                    notice(wifi.isEmpty()?"Dashboard password saved.":"Saved. Rejoin the hotspot with the new password.");
                }catch(Exception e){
                    notice("Check both passwords and connect to rover Wi-Fi or USB Ethernet.");
                }
            });
        }
        @JavascriptInterface public void checkIPs(){if(!usb.busy())Wireless.checkIPs();}
        @JavascriptInterface public void echo(boolean udp){Wireless.echo(udp);}
        @JavascriptInterface public String wirelessStatus(){
            try{return new JSONObject().put("busy",Wireless.active.get()).put("note",Wireless.note)
                .put("probeAge",Wireless.probeAge()).put("roverIP",Wireless.roverIP).put("masterIP",Wireless.masterIP).put("pct",Wireless.percent).toString();}catch(Exception e){return "{}";}
        }
        @JavascriptInterface public void flashUsb(){if("range".equals("@APP_TARGET@"))runOnUiThread(usb::flash);}
        @JavascriptInterface public void serialConnect(){runOnUiThread(usb::connectDashboard);}
        @JavascriptInterface public String transport(){
            try{
                BoardUsb active=Link.usb;
                return new JSONObject().put("usb",active!=null).put("port",active==null?usb.available():active.portName())
                    .put("base",active!=null&&active.base).put("network",Link.networkName()).put("busy",usb.busy()).put("note",Link.serialNote).toString();}
            catch(Exception e){return "{}";}
        }
        @JavascriptInterface public void pickPhoto(){runOnUiThread(photos::pick);}
        @JavascriptInterface public String photoList(){return photos.list();}
        @JavascriptInterface public String photoSelected(){return photos.selected();}
        @JavascriptInterface public void photoSelect(String id){photos.select(id);}
        @JavascriptInterface public boolean photoSave(String id,String data){return photos.save(id,data);}
        @JavascriptInterface public boolean photoRemove(String id){return photos.remove(id);}
        @JavascriptInterface public void photoGPS(boolean on){runOnUiThread(()->{if(on)photos.start();else photos.stop();});}
        private volatile String rtk="";
        private volatile long rtkTime=0;
        private final java.util.concurrent.atomic.AtomicBoolean requestingRtk=new java.util.concurrent.atomic.AtomicBoolean();
        @JavascriptInterface public String rtkState(){
            if(requestingRtk.compareAndSet(false,true))Link.io.execute(()->{
                try{rtk=Link.fetch("rtk/state",null);rtkTime=SystemClock.elapsedRealtime();}
                catch(Exception e){rtk="";}
                finally{requestingRtk.set(false);}
            });
            return SystemClock.elapsedRealtime()-rtkTime<3500?rtk:"";
        }
        @JavascriptInterface public boolean rtkSet(String data){
            if(data==null||!data.matches("(gp [01]( [0-9]{1,10}){6}|[0-9]{1,7} [0-9]{1,4} [0-9]{1,7}|output [012]|wifi (scan|pause|resume|forget|forward [1-4] (0|6|17) [0-9]{1,5} [0-9]{1,3} [0-9]{1,5}|join [0-9]{1,2} [0-9a-f]{2,64} [0-9a-f]{16,126}))")||
               (Link.usb!=null&&data.equals("output 2")))return false;
            Link.io.execute(()->{
                try{Link.fetch("rtk",data);}
                catch(Exception e){notice("RTK command failed. Check the board connection.");}
            });
            return true;
        }
        @JavascriptInterface public void displayTheme(boolean light){
            runOnUiThread(()->{
                if(isFinishing()||isDestroyed())return;
                int color=light?0xfff8f8fa:0xff111113;
                getWindow().setStatusBarColor(color);
                getWindow().setNavigationBarColor(color);
                android.view.View decor=getWindow().getDecorView();
                int flags=android.view.View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR|
                    android.view.View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                int old=decor.getSystemUiVisibility();
                decor.setSystemUiVisibility(light?old|flags:old&~flags);
                view.setBackgroundColor(color);
            });
        }
        @JavascriptInterface public boolean keepScreen(){
            return getSharedPreferences("display",MODE_PRIVATE).getBoolean("awake",false);
        }
        @JavascriptInterface public void setKeepScreen(boolean enabled){
            getSharedPreferences("display",MODE_PRIVATE).edit().putBoolean("awake",enabled).apply();
            runOnUiThread(()->view.setKeepScreenOn(enabled));
        }
        @JavascriptInterface public String state(){return SystemClock.elapsedRealtime()-Link.at<2600?Link.latest:"";}
        @JavascriptInterface public String command(String data){
            if(data==null||!data.matches("[0-9]{1,5}( [0-9]{1,5}){4}"))return "";
            Link.io.execute(()->{try{Link.fetch("cmd",data);}catch(Exception e){notice("Command failed. Check USB or the rover hotspot and wait for any transfer to finish.");}});
            return "Queued";
        }
        @JavascriptInterface public void gps(boolean on){
            runOnUiThread(()->{if(on)startGPS();else stopService(new Intent(Main.this,Survey.class));});
        }
        @JavascriptInterface public boolean setMaster(String value){
            if(Survey.current!=null || value==null)return false;
            MasterPoint point=MasterPoint.parse(value);
            if(point==null && !value.isEmpty())return false;
            return getSharedPreferences("radioSite",MODE_PRIVATE).edit()
                .putString("master",point==null?"":point.encode()).commit();
        }
        @JavascriptInterface public String status(){
            try{
                Survey active=Survey.current;
                MasterPoint point=active==null?Survey.saved(Main.this):active.master;
                JSONObject data=new JSONObject().put("master",point==null?"":point.encode())
                    .put("record",active!=null).put("error",Survey.error)
                    .put("files",new JSONArray(Arrays.asList(Survey.files(Main.this)))).put("pack",tileInfo);
                Location l=Survey.fix;
                if(active!=null&&point!=null&&l!=null)
                    data.put("distance",point.metres(l.getLatitude(),l.getLongitude()));
                if(l!=null)data.put("lat",l.getLatitude()).put("lon",l.getLongitude()).put("acc",l.getAccuracy())
                    .put("age",SystemClock.elapsedRealtime()-l.getElapsedRealtimeNanos()/1000000L);
                return data.toString();
            }catch(Exception ex){return "{}";}
        }
        @JavascriptInterface public String rows(String name,int offset){
            if(name==null||!name.matches("walk-[0-9]+\\.csv")||offset<0)return "";
            try(RandomAccessFile f=new RandomAccessFile(new File(Survey.folder(Main.this),name),"r")){
                if(f.length()<=offset)return "";
                f.seek(offset);byte[] b=new byte[65536];int n=f.read(b);
                while(n>0&&b[n-1]!='\n')n--;
                return new String(b,0,n,StandardCharsets.US_ASCII);
            }catch(Exception e){return "";}
        }
        @JavascriptInterface public void export(String name){
            if(name==null||!name.matches("walk-[0-9]+\\.csv|rover\\.csv"))return;
            runOnUiThread(()->{
                BoardUsb active=Link.usb;
                exportName="rover.csv".equals(name)&&active!=null&&active.base?"base.csv":name;
                startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                    .setType("text/csv").putExtra(Intent.EXTRA_TITLE,exportName),EXPORT);
            });
        }
        @JavascriptInterface public void load(){
            runOnUiThread(()->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),IMPORT));
        }
    }
}
