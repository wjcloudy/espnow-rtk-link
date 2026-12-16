// Build on a host with c++ -std=c++17 tests/rtcm.cpp -o codec-test
#include "../src/rtcm.h"
#include <cassert>

int main(){
    assert(codecTest());
    Decoder decoder;
    uint8_t frame[maxRtcm];
    unsigned seen=0;
    for(unsigned len=8;len<=maxRtcm;len++){
        makeSimulation(frame,len);
        auto accept=[&](const uint8_t* p,unsigned n){
            assert(n==len && validRtcm(p,n));
            ++seen;
        };
        decoder.feed(0xd3,0,accept);
        decoder.feed(0x00,0,accept);
        for(unsigned i=0;i<len;i++)decoder.feed(frame[i],300,accept);
    }
    assert(seen==maxRtcm-7);
    for(unsigned i=0;i<120;i++)decoder.feed(frame[i],350,[](auto,auto){assert(false);});
    uint8_t simulated[188];makeSimulation(simulated,sizeof(simulated));
    assert(validRtcm(simulated,sizeof(simulated)));
    for(unsigned i=120;i<maxRtcm;i++)decoder.feed(frame[i],400,[&](auto,auto){++seen;});
    assert(seen==maxRtcm-6);
    assert(decoder.bad==seen-1);
}
