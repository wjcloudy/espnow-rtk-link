#pragma once
#include <stdint.h>
#include <string.h>

// The peer serializes datagrams. A new first fragment supersedes any partial one.
struct IpFragments {
    enum Result {More,Complete,Invalid};
    uint8_t bytes[1500];
    uint32_t id=0,started=0,lastPart=0;
    uint16_t size=0,total=0;
    void reset(){size=total=0;}
    Result add(uint32_t packet,uint32_t offset,uint32_t length,
               const uint8_t* data,unsigned n,uint32_t now){
        if(length<20||length>sizeof(bytes)||!n||offset>=length||n>length-offset){
            reset();return Invalid;
        }
        if(!offset){id=packet;size=0;total=length;started=lastPart=now;}
        // At 1 kbit/s a full datagram takes at least 11.65 s. Time out
        // inactivity between parts, and bound even a trickle of short parts.
        if(packet!=id||offset!=size||length!=total||now-lastPart>2500||now-started>20000){
            reset();return Invalid;
        }
        lastPart=now;
        memcpy(bytes+offset,data,n);size+=n;
        if(size<total)return More;
        total=0;
        unsigned header=(bytes[0]&15)*4;
        if((bytes[0]>>4)!=4||header<20||header>size||((bytes[2]<<8)|bytes[3])!=size){
            reset();return Invalid;
        }
        return Complete;
    }
};
