package uk.rangepair.field;

// Console transport only. ROM flashing uses a separate WROOM-only path.
final class UsbSerial {
    static final int NONE=0,CP210=1,CH343=2,CDC=3;
    static int kind(int vid,int pid,boolean s3){
        if(!s3)return vid==0x10c4&&pid==0xea60?CP210:NONE;
        if(vid==0x1a86&&pid==0x55d3)return CH343;
        if(vid==0x303a&&(pid==0x1001||pid==0x4001))return CDC;
        return NONE;
    }
    static String name(int kind){
        return kind==CDC?"USB / OTG · CDC":kind==CH343?"USB / UART · CH343":kind==CP210?"USB · CP210x":"";
    }
    static boolean acceptsData(int kind,int cls,int id,int control){
        // NCM on the same ESP32 uses a different control/data interface pair.
        return kind==CDC?control>=0&&cls==10&&id==control+1:kind==CH343||kind==CP210;
    }
    static int role(String s){
        if(s.regionMatches(true,0,"ROVER mac=@ROVER@ ",0,"ROVER mac=@ROVER@ ".length()))return 1;
        if(s.regionMatches(true,0,"MASTER mac=@MASTER@ ",0,"MASTER mac=@MASTER@ ".length()))return 2;
        return 0;
    }
}
