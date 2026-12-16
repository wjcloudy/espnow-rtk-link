package uk.rangepair.field;

import android.net.Network;
import java.io.IOException;
import java.net.Proxy;
import java.net.URL;
import java.security.GeneralSecurityException;
import java.security.MessageDigest;
import java.security.cert.CertificateException;
import java.security.cert.X509Certificate;
import javax.net.ssl.*;

final class DashboardTls {
    private static SSLSocketFactory factory;

    // This trust store is restricted to the provisioned leaf. Android still
    // checks the IP subjectAltName. No platform-wide TLS options are changed.
    private static synchronized SSLSocketFactory sockets() throws IOException {
        if(factory!=null)return factory;
        try{
            X509TrustManager trust=new X509TrustManager(){
                public X509Certificate[] getAcceptedIssuers(){return new X509Certificate[0];}
                public void checkClientTrusted(X509Certificate[] chain,String type)throws CertificateException{
                    throw new CertificateException("Unexpected client");
                }
                public void checkServerTrusted(X509Certificate[] chain,String type)throws CertificateException{
                    if(chain==null||chain.length==0)throw new CertificateException("Missing rover identity");
                    chain[0].checkValidity();
                    try{
                        byte[] hash=MessageDigest.getInstance("SHA-256").digest(chain[0].getEncoded());
                        byte[] expected=android.util.Base64.decode("@DASH_PIN@",android.util.Base64.NO_WRAP);
                        if(!MessageDigest.isEqual(expected,hash))throw new CertificateException("Wrong rover identity");
                    }catch(GeneralSecurityException e){throw new CertificateException("Rover certificate rejected",e);}
                }
            };
            SSLContext context=SSLContext.getInstance("TLS");
            context.init(null,new TrustManager[]{trust},null);
            factory=context.getSocketFactory();
            return factory;
        }catch(GeneralSecurityException e){throw new IOException("TLS unavailable",e);}
    }
    static HttpsURLConnection open(Network net,String path)throws IOException{
        HttpsURLConnection c=(HttpsURLConnection)net.openConnection(
            new URL("https://192.168.4.1/"+path),Proxy.NO_PROXY);
        c.setSSLSocketFactory(sockets());
        c.setInstanceFollowRedirects(false);
        c.setUseCaches(false);
        c.setRequestProperty("Authorization","@DASH_AUTH@");
        c.setRequestProperty("X-RangePair-Device","@DEVICE_TOKEN@");
        return c;
    }
}
