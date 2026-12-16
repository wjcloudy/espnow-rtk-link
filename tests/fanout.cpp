#include <cassert>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include "../src/rtcm.h"
namespace corrections {
constexpr unsigned fragment=212,maxAge=1500;
struct Frame{uint32_t born,number,len,pos,tries;bool sim;uint8_t data[maxRtcm];};
int primary=0;
bool sendSlice(){if(primary){primary--;return true;}return false;}
}
constexpr int extra=3,bootId=11,RT_SIM=1,RT_CORRECTION=2;
unsigned now,arrived[4],parts[4],failed;
uint8_t reconstructed[4][maxRtcm];
unsigned millis(){return now;}
bool used(int){return true;}
struct Peer{
    unsigned head,depth,serial,expired;
    corrections::Frame queue[24];
    bool online;
    bool ready(){return online;}
} list[extra];
struct H{unsigned kind,packed;};
H frame(unsigned k,int boot,unsigned seq,unsigned count){assert(boot==bootId&&seq);return {k,count};}
bool sendFrame(H h,unsigned n,uint8_t* data,unsigned slot){
    assert(slot>=1&&slot<=3&&h.kind==RT_CORRECTION&&n<=214&&n>=3);
    if(slot==2){failed++;return false;}
    unsigned offset=h.packed>>16,size=h.packed&65535;
    assert(offset==parts[slot]&&offset+n-2<=size&&size<=maxRtcm);
    memcpy(reconstructed[slot]+offset,data+2,n-2);parts[slot]+=n-2;
    if(parts[slot]==size){
        assert(validRtcm(reconstructed[slot],size));
        parts[slot]=0;arrived[slot]++;
    }
    return true;
}
#include "../src/fanout.h"
int main(){
    uint8_t bytes[maxRtcm];makeSimulation(bytes,sizeof(bytes));
    for(auto& p:list)p.online=true;
    corrections::primary=6;
    correctionsIn(bytes,sizeof(bytes),false);
    for(int i=0;i<30;i++)transmitCorrection();
    assert(!corrections::primary&&arrived[1]==1&&arrived[3]==1&&list[1].expired==1&&failed==3);
    assert(!memcmp(bytes,reconstructed[1],sizeof(bytes))&&!memcmp(bytes,reconstructed[3],sizeof(bytes)));
    list[2].online=false;
    for(int i=0;i<30;i++)correctionsIn(bytes,sizeof(bytes),false);
    assert(list[0].depth==24&&list[0].expired==6&&!list[2].depth);
    now+=1600;
    for(int i=0;i<60;i++)transmitCorrection();
    assert(!list[0].depth&&arrived[1]==1&&list[0].expired==30);
}
