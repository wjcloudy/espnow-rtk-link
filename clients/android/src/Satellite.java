package uk.rangepair.field;

import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.text.InputType;
import android.util.Base64;
import android.webkit.WebResourceResponse;
import android.widget.EditText;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.*;
import javax.crypto.*;
import javax.crypto.spec.GCMParameterSpec;
import org.json.JSONObject;

// The dashboard WebView only sees local paths. Neither the key nor the
// Google session token is returned to JavaScript, the boards or a backup.
final class Satellite {
    private static final String ALIAS="rp-map-tiles";
    private final Main activity;
    private final SharedPreferences prefs;
    private final String signature;
    private volatile int generation;
    private volatile String token;
    private long expires;
    private volatile String problem="";
    Satellite(Main a){
        activity=a;
        prefs=a.getSharedPreferences("onlineMap",Context.MODE_PRIVATE);
        String hash="";
        try{
            byte[] cert=a.getPackageManager().getPackageInfo(a.getPackageName(),PackageManager.GET_SIGNATURES).signatures[0].toByteArray();
            StringBuilder s=new StringBuilder();
            for(byte b:MessageDigest.getInstance("SHA-1").digest(cert))s.append(String.format(Locale.US,"%02X",b&255));
            hash=s.toString();
        }catch(Exception ignored){}
        signature=hash;
    }
    private SecretKey secret()throws Exception{
        KeyStore store=KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        if(store.containsAlias(ALIAS))return (SecretKey)store.getKey(ALIAS,null);
        KeyGenerator g=KeyGenerator.getInstance("AES","AndroidKeyStore");
        g.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return g.generateKey();
    }
    private String key()throws Exception{
        Cipher c=Cipher.getInstance("AES/GCM/NoPadding");
        c.init(Cipher.DECRYPT_MODE,secret(),new GCMParameterSpec(128,Base64.decode(prefs.getString("iv",""),0)));
        return new String(c.doFinal(Base64.decode(prefs.getString("k",""),0)),StandardCharsets.UTF_8);
    }
    private void replace(String next){
        try{
            SharedPreferences.Editor e=prefs.edit().clear();
            if(next!=null){
                if(!next.matches("[a-zA-Z0-9_-]{24,128}")){activity.notice("Check the Google API key.");return;}
                Cipher c=Cipher.getInstance("AES/GCM/NoPadding");c.init(Cipher.ENCRYPT_MODE,secret());
                e.putString("iv",Base64.encodeToString(c.getIV(),Base64.NO_WRAP));
                e.putString("k",Base64.encodeToString(c.doFinal(next.getBytes(StandardCharsets.UTF_8)),Base64.NO_WRAP));
            }
            e.apply();generation++;token=null;problem="";
            activity.view.evaluateJavascript("window.GoogleLayer?.reset()",null);
        }catch(Exception ex){activity.notice("Unable to save the key on this phone.");}
    }
    void configure(){
        EditText field=new EditText(activity);
        field.setSingleLine(true);
        field.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);
        field.setImportantForAutofill(android.view.View.IMPORTANT_FOR_AUTOFILL_NO);
        field.setHint("Google Map Tiles API key");
        AlertDialog.Builder dialog=new AlertDialog.Builder(activity).setTitle("Online satellite imagery")
            .setMessage("Enable Map Tiles API and set a quota in Google Cloud. Google may charge per tile. Only the visible map area is requested. The key stays encrypted on this phone and is sent only to Google.\n\nAndroid package\n"+activity.getPackageName()+"\nSigning SHA-1\n"+signature)
            .setView(field).setNegativeButton("Cancel",null)
            .setPositiveButton("Save key",(d,i)->replace(field.getText().toString().trim()));
        if(ready())dialog.setNeutralButton("Remove key",(d,i)->replace(null));
        dialog.show();
    }
    boolean ready(){return prefs.contains("k");}
    String error(){return problem;}
    private byte[] request(String path,boolean create,boolean image,int gen)throws Exception{
        if(gen!=generation||!ready())throw new IOException();
        String url="https://tile.googleapis.com/"+path+(create?"?":"&")+"key="+Uri.encode(key());
        HttpURLConnection c=(HttpURLConnection)new URL(url).openConnection();
        try{
            c.setConnectTimeout(6000);c.setReadTimeout(8000);
            c.setInstanceFollowRedirects(false);c.setUseCaches(false);
            c.setRequestProperty("X-Android-Package",activity.getPackageName());
            c.setRequestProperty("X-Android-Cert",signature);
            if(create){
                c.setRequestMethod("POST");c.setDoOutput(true);
                c.setRequestProperty("Content-Type","application/json");
                JSONObject settings=new JSONObject().put("mapType","satellite").put("language","en-US")
                    .put("region",Locale.getDefault().getCountry().matches("[A-Z]{2}")?Locale.getDefault().getCountry():"US")
                    .put("imageFormat","jpeg");
                try(OutputStream out=c.getOutputStream()){out.write(settings.toString().getBytes(StandardCharsets.UTF_8));}
            }
            int code=c.getResponseCode();
            if(code!=200){
                problem=code==429?"Google Maps quota reached.":code==403||code==401||code==400?
                    "Check the Map Tiles API key, billing and restrictions.":"No satellite imagery here. Try zooming out.";
                throw new IOException();
            }
            if(image&&(c.getContentType()==null||!c.getContentType().toLowerCase(Locale.US).startsWith("image/jpeg")))throw new IOException();
            try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
                byte[] block=new byte[8192];int n;
                while((n=in.read(block))!=-1){
                    if(out.size()+n>1048576||gen!=generation)throw new IOException();
                    out.write(block,0,n);
                }
                return out.toByteArray();
            }
        }finally{c.disconnect();}
    }
    private synchronized String session(int gen)throws Exception{
        if(token==null||System.currentTimeMillis()+60000>=expires){
            JSONObject s=new JSONObject(new String(request("v1/createSession",true,false,gen),StandardCharsets.UTF_8));
            if(gen!=generation)throw new IOException();
            expires=1000L*s.getLong("expiry");
            token=s.getString("session");
        }
        return Uri.encode(token);
    }
    WebResourceResponse read(Uri uri){
        try{
            if(!ready())throw new IOException();
            List<String> p=uri.getPathSegments();
            int gen=generation,z=Integer.parseInt(p.get(2));
            if(z<0||z>22)throw new IOException();
            boolean image="tile".equals(p.get(1));
            String path;
            if(image&&p.size()==5){
                int x=Integer.parseInt(p.get(3)),y=Integer.parseInt(p.get(4));
                if(x<0||x>=1<<z||y<0||y>=1<<z)throw new IOException();
                path="v1/2dtiles/"+z+"/"+x+"/"+y+"?session="+session(gen);
            }else if(!image&&"view".equals(p.get(1))&&p.size()==7){
                problem="";
                double north=Double.parseDouble(p.get(3)),south=Double.parseDouble(p.get(4));
                double east=Double.parseDouble(p.get(5)),west=Double.parseDouble(p.get(6));
                if(!(north>south&&north<=86&&south>=-86&&west<east&&east<=180&&west>=-180))throw new IOException();
                path="tile/v1/viewport?zoom="+z+"&north="+north+"&south="+south+"&east="+east+"&west="+west+"&session="+session(gen);
            }else throw new IOException();
            byte[] data=request(path,false,image,gen);
            if(!image){
                JSONObject v=new JSONObject(new String(data,StandardCharsets.UTF_8));
                data=new JSONObject().put("copyright",v.getString("copyright"))
                    .put("maxZoomRects",v.optJSONArray("maxZoomRects")).toString().getBytes(StandardCharsets.UTF_8);
            }
            return new WebResourceResponse(image?"image/jpeg":"application/json",image?null:"UTF-8",200,"OK",
                Collections.singletonMap("Cache-Control","no-store"),new ByteArrayInputStream(data));
        }catch(Exception ex){
            if(problem.isEmpty())problem="Satellite unavailable. Check internet access and try again.";
            return new WebResourceResponse("text/plain","UTF-8",503,"Unavailable",null,new ByteArrayInputStream(new byte[0]));
        }
    }
}
