#pragma once
#include <stdint.h>
#include <string.h>
// CRC-24Q and MSM mask extraction from wjcloudy/rtk1010-router (MIT).
static uint32_t rtcmCrc24q(const uint8_t* buf, int size)
{
    static const uint32_t t[] = {
        0x000000, 0x01864CFB, 0x038AD50D, 0x020C99F6, 0x0793E6E1, 0x0615AA1A, 0x041933EC, 0x059F7F17,
        0x0FA18139, 0x0E27CDC2, 0x0C2B5434, 0x0DAD18CF, 0x083267D8, 0x09B42B23, 0x0BB8B2D5, 0x0A3EFE2E };
    uint32_t crc = 0;
    for(int i = 0; i < size; i++) {
        crc ^= (uint32_t)buf[i] << 16;
        crc = (crc << 4) ^ t[(crc >> 20) & 0x0F];
        crc = (crc << 4) ^ t[(crc >> 20) & 0x0F];
    }
    return crc & 0xFFFFFF;
}

// Read len bits (big-endian) from a byte buffer at bit offset pos.
static uint64_t rtcmGetBits(const uint8_t* p, int pos, int len)
{
    uint64_t v = 0;
    for(int i = pos; i < pos + len; i++) v = (v << 1) | ((p[i >> 3] >> (7 - (i & 7))) & 1);
    return v;
}

constexpr unsigned maxRtcm=1029;
inline unsigned frameBytes(const uint8_t* p){return 6+((p[1]&3)<<8)+p[2];}
inline bool validRtcm(const uint8_t* p,unsigned n){
    return n>=8 && n<=maxRtcm && p[0]==0xd3 && !(p[1]&0xfc) && frameBytes(p)==n && !rtcmCrc24q(p,n);
}
inline unsigned messageType(const uint8_t* p){return (p[3]<<4)|(p[4]>>4);}
inline int msmSatellites(const uint8_t* p,unsigned n){
    unsigned t=messageType(p);
    return t>=1071 && t<=1137 && t%10>=1 && t%10<=7 && n>=24 ?
        __builtin_popcountll(rtcmGetBits(p+3,73,64)) : -1;
}

// Keep a possible embedded sync byte after a damaged header or bad CRC.
struct Decoder {
    uint8_t data[maxRtcm];
    unsigned used=0, bad=0;
    uint32_t last=0;
    void remove(unsigned n){
        used-=n;
        if(used)memmove(data,data+n,used);
    }
    template<typename Emit>
    void feed(uint8_t b,uint32_t now,Emit emit){
        if(used && now-last>250){used=0;bad++;}
        last=now;
        data[used++]=b;
        while(used){
            if(data[0]!=0xd3){remove(1);continue;}
            if(used<2)return;
            if(data[1]&0xfc){bad++;remove(1);continue;}
            if(used<3)return;
            unsigned n=frameBytes(data);
            if(n<8){bad++;remove(1);continue;}
            if(used<n)return;
            if(validRtcm(data,n)){emit(data,n);remove(n);}
            else {bad++;remove(1);}
        }
    }
};

inline void makeSimulation(uint8_t* p,unsigned n){
    memset(p,0x55,n);
    p[0]=0xd3;p[1]=(n-6)>>8;p[2]=uint8_t(n-6);
    p[3]=0xff;p[4]=0xf0;
    uint32_t crc=rtcmCrc24q(p,n-3);
    p[n-3]=crc>>16;p[n-2]=uint8_t(crc>>8);p[n-1]=uint8_t(crc);
}

inline bool codecTest(){
    const uint8_t check[]="123456789";
    if(rtcmCrc24q(check,9)!=0xcde703)return false;
    Decoder d;
    uint8_t buf[maxRtcm];
    unsigned hits=0;
    auto checkFrame=[&](const uint8_t* p,unsigned n){
        if(validRtcm(p,n)&&n==maxRtcm&&messageType(p)==4095)hits++;
    };
    makeSimulation(buf,sizeof(buf));
    buf[7]^=1;
    for(auto b:buf)d.feed(b,10,checkFrame);
    if(hits||!d.bad)return false;
    d.feed(0xd3,300,checkFrame);
    d.feed(0xff,301,checkFrame);
    buf[7]^=1;
    for(auto b:buf)d.feed(b,600,checkFrame);
    if(hits!=1)return false;
    memset(buf,0,sizeof(buf));
    buf[3]=1077>>4;buf[4]=(1077&15)<<4;
    buf[12]=0x60;buf[20]=0x80;
    return msmSatellites(buf,24)==3&&msmSatellites(buf,23)==-1;
}
