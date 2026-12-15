package uk.rangepair.field;

import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;

// ESP32 ROM protocol. The transport can be Android USB host or the serial bench harness.
// Only writes this pair's application partition. No arbitrary address or file selection.
final class RomFlasher {
    interface Port {
        void lines(boolean dtr,boolean rts)throws Exception;
        void transmit(byte[] bytes)throws Exception;
        int receive(byte[] bytes,int timeout)throws Exception;
        boolean confirm(String role,String mac)throws Exception;
        void progress(String message,int percent);
    }
    static final int OFFSET=0x10000,BLOCK=1024;
    final Port port;
    private final byte[] rx=new byte[2048];
    private int cursor=0,limit=0;
    RomFlasher(Port port){this.port=port;}
    private static byte[] words(int... v){
        ByteBuffer b=ByteBuffer.allocate(4*v.length).order(ByteOrder.LITTLE_ENDIAN);
        for(int n:v)b.putInt(n);
        return b.array();
    }
    static String hex(byte[] bytes){
        StringBuilder s=new StringBuilder();
        for(byte b:bytes)s.append(String.format(Locale.US,"%02x",b&255));
        return s.toString();
    }
    private static void escape(ByteArrayOutputStream out,byte[] bytes){
        for(byte b:bytes){
            if((b&255)==192){out.write(219);out.write(220);}
            else if((b&255)==219){out.write(219);out.write(221);}
            else out.write(b);
        }
    }
    private byte[] command(int op,byte[] data,int checksum,int ms)throws Exception{
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        out.write(192);escape(out,words((data.length<<16)|(op<<8),checksum));escape(out,data);out.write(192);
        port.transmit(out.toByteArray());
        long until=System.nanoTime()+1000000L*ms;
        byte[] reply=new byte[512];int n=-1;boolean esc=false;
        while(System.nanoTime()<until){
            if(cursor>=limit){
                cursor=0;limit=port.receive(rx,Math.max(1,(int)Math.min(350,(until-System.nanoTime())/1000000L)));
                if(limit<=0)continue;
            }
            int v=rx[cursor++]&255;
            if(v==192){
                if(n>=12 && reply[0]==1 && (reply[1]&255)==op &&
                        ((reply[2]&255)|((reply[3]&255)<<8))==n-8){
                    if(reply[n-4]!=0)throw new IOException("ROM error "+(reply[n-3]&255)+" on command "+op);
                    return Arrays.copyOf(reply,n);
                }
                n=0;esc=false;continue;
            }
            if(n<0)continue;
            if(esc){esc=false;if(v==220)v=192;else if(v==221)v=219;else{n=-1;continue;}}
            else if(v==219){esc=true;continue;}
            if(n>=reply.length){n=-1;continue;}
            reply[n++]=(byte)v;
        }
        throw new IOException("No reply to ROM command "+op);
    }
    private int readReg(int address)throws Exception{
        return ByteBuffer.wrap(command(10,words(address),0,1800)).order(ByteOrder.LITTLE_ENDIAN).getInt(4);
    }
    private void sync()throws Exception{
        byte[] packet=new byte[36];Arrays.fill(packet,(byte)0x55);
        packet[0]=7;packet[1]=7;packet[2]=18;packet[3]=32;
        for(int attempt=0;attempt<3;attempt++){
            cursor=limit=0;
            port.lines(false,true);Thread.sleep(120);
            port.lines(true,false);Thread.sleep(attempt==1?450:80);port.lines(false,false);
            for(int trial=0;trial<5;trial++){
                try{command(8,packet,0,450);return;}catch(IOException ignored){}
            }
        }
        throw new IOException("No bootloader response. Retry while holding BOOT until the board is identified.");
    }
    private String identify()throws Exception{
        if(readReg(0x40001000)!=0x00F01D83)throw new IOException("Expected an original ESP32");
        int hi=readReg(0x3ff5a008),lo=readReg(0x3ff5a004);
        String mac=String.format(Locale.US,"%04X%08X",hi&65535,lo);
        if(!mac.equals("@MASTER_HEX@")&&!mac.equals("@ROVER_HEX@"))
            throw new IOException("Unrecognised board. Only the paired master and rover are supported.");
        if((Integer.bitCount(readReg(0x3ff5a000)&0x07f00000)&1)!=0||(readReg(0x3ff5a018)&0x30)!=0)
            throw new IOException("This board requires secure boot or flash encryption. Update stopped.");
        return mac;
    }
    void run(byte[] image,String expectedSha)throws Exception{
        if(image.length<24||image.length>0x140000||(image[0]&255)!=233||image[12]!=0||image[13]!=0||
            !hex(MessageDigest.getInstance("SHA-256").digest(image)).equalsIgnoreCase(expectedSha))
            throw new IOException("Bundled firmware check failed.");
        String role="";boolean success=false,cancelled=false;
        try{
            port.progress("Connecting to ESP32 bootloader…",0);sync();
            String mac=identify();
            role=mac.equals("@MASTER_HEX@")?"Master":"Rover";
            if(!port.confirm(role,mac.replaceAll("(..)(?!$)","$1:"))){cancelled=true;return;}
            if(!mac.equals(identify()))throw new IOException("Device changed. Retry.");
            port.progress("Preparing "+role+" app partition…",1);
            command(13,words(0,0),0,3000);
            command(11,words(0,4194304,65536,4096,256,65535),0,3000);
            // Read-only ROM digest of the 4 MB WROOM partition map, before
            // either app0 or the OTA-selection sectors can be erased.
            byte[] table=command(19,words(0x8000,3072,0,0),0,10000);
            if(table.length!=44||!new String(table,8,32,StandardCharsets.US_ASCII)
                    .equalsIgnoreCase("a039c66cd3488176037b616b7595fe72"))
                throw new IOException("Unexpected partition layout. Use wired PlatformIO provisioning.");
            int count=(image.length+BLOCK-1)/BLOCK;
            command(2,words(image.length,count,BLOCK,OFFSET),0,45000);
            byte[] data=new byte[BLOCK+16];int last=-1;
            for(int i=0;i<count;i++){
                System.arraycopy(words(BLOCK,i,0,0),0,data,0,16);
                Arrays.fill(data,16,data.length,(byte)255);
                System.arraycopy(image,i*BLOCK,data,16,Math.min(BLOCK,image.length-i*BLOCK));
                int check=239;
                for(int j=16;j<data.length;j++)check^=data[j]&255;
                command(3,data,check,5000);
                int pct=2+95*(i+1)/count;
                if(pct!=last){port.progress("Writing "+role+" · "+pct+"%",pct);last=pct;}
            }
            port.progress("Verifying "+role+" flash…",98);
            byte[] result=command(19,words(OFFSET,image.length,0,0),0,15000);
            String digest=hex(MessageDigest.getInstance("MD5").digest(image));
            if(result.length!=44||!new String(result,8,32,StandardCharsets.US_ASCII).equalsIgnoreCase(digest))
                throw new IOException("Flash verification failed. Reconnect and retry.");
            // Existing OTA installations may boot app1. Clear only the two
            // OTA-selection sectors after the replacement app0 has verified.
            port.progress("Selecting verified app partition…",99);
            command(2,words(8192,8,BLOCK,0xe000),0,10000);
            Arrays.fill(data,16,data.length,(byte)255);
            for(int i=0;i<8;i++){
                System.arraycopy(words(BLOCK,i,0,0),0,data,0,16);
                command(3,data,239,5000);
            }
            byte[] flags=new byte[8192];Arrays.fill(flags,(byte)255);
            byte[] selected=command(19,words(0xe000,8192,0,0),0,8000);
            if(selected.length!=44||!new String(selected,8,32,StandardCharsets.US_ASCII)
                    .equalsIgnoreCase(hex(MessageDigest.getInstance("MD5").digest(flags))))
                throw new IOException("Could not verify the boot selection.");
            success=true;
        }finally{
            try{port.lines(false,true);Thread.sleep(120);port.lines(false,false);}
            catch(Exception e){if(success)throw new IOException("Verified. Reconnect USB to restart the board.");}
            if(success)port.progress(role+" verified and restarted.",100);
            if(cancelled)port.progress("Cancelled. No firmware written.",0);
        }
    }
}
