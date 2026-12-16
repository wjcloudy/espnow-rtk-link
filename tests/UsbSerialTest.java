package uk.rangepair.field;

import static uk.rangepair.field.UsbSerial.*;

public final class UsbSerialTest {
    static void check(boolean condition) {
        if (!condition) throw new AssertionError();
    }
    public static void main(String[] args) {
        check(kind(0x10c4,0xea60,false)==CP210);
        check(kind(0x10c4,0xea60,true)==NONE);
        check(kind(0x1a86,0x55d3,true)==CH343);
        check(kind(0x1a86,0x55d3,false)==NONE);
        check(kind(0x303a,0x1001,true)==CDC);
        check(kind(0x303a,0x4001,true)==CDC);
        check(kind(0x303a,0x4002,true)==NONE);
        check(acceptsData(CDC,10,1,0));
        check(acceptsData(CDC,10,3,2));
        check(!acceptsData(CDC,10,3,0)); // Ethernet data interface
        check(!acceptsData(CDC,10,0,-1));
        check(!acceptsData(CDC,2,1,0));
        check(role("ROVER mac=@ROVER@ peer=")==1);
        check(role("MASTER mac=@MASTER@ peer=")==2);
        check(role("ROVER mac=@MASTER@ peer=")==0);
        check(role("MASTER mac=@MASTER@0 peer=")==0);
    }
}
