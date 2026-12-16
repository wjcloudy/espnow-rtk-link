#include <cassert>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../src/ip_fragments.h"
constexpr int extra=3,RP_IP_FRAGMENT=40;
constexpr unsigned SLICE=208;
unsigned ipDrops,ipTx,primarySends;
struct Datagram {uint16_t size;uint8_t bytes[1500];};
struct Peer{
    Datagram* ip=nullptr;
    Datagram* tx=nullptr;
    unsigned offset=0,failures=0,pkt=0,txCount=0,loss=0;
    bool active(){return true;}
}list[extra];
Datagram *outgoing=nullptr,*ipQueue=nullptr;
bool used(int){return true;}
bool uxQueueMessagesWaiting(Datagram* p){return p!=nullptr;}
bool xQueueReceive(Datagram*& p,Datagram** dest,int){*dest=p;p=nullptr;return *dest;}
void sendIP(){free(ipQueue);ipQueue=nullptr;primarySends++;}
struct Fragment{unsigned id,offset,size;};
Fragment frame(int k,unsigned pkt,unsigned offset,unsigned size){
    assert(k==RP_IP_FRAGMENT);return {pkt,offset,size};
}
IpFragments collector[extra];
unsigned done[extra];
bool sendFrame(Fragment f,unsigned n,uint8_t* bytes,unsigned slot){
    assert(slot>0&&slot<=extra);if(slot==2)return false;
    auto& rx=collector[slot-1];
    auto result=rx.add(f.id,f.offset,f.size,bytes,n,100);
    assert(result!=IpFragments::Invalid);
    if(result==IpFragments::Complete){
        for(unsigned i=20;i<f.size;i++)assert(rx.bytes[i]==slot);
        done[slot-1]++;
    }
    return true;
}
#include "../src/fleet_ip.h"
int main(){
    for(int i=0;i<extra;i++){
        auto* p=list[i].ip=(Datagram*)calloc(1,sizeof(Datagram));p->size=1500;
        memset(p->bytes,i+1,1500);p->bytes[0]=0x45;p->bytes[2]=5;p->bytes[3]=220;
    }
    ipQueue=(Datagram*)calloc(1,sizeof(Datagram));
    assert(queuedIP());
    for(int i=0;i<4;i++)assert(sendNext());
    assert(primarySends==1&&list[0].offset==208&&list[2].offset==208&&list[1].failures==1);
    for(int i=0;i<30;i++)sendNext();
    assert(!queuedIP()&&done[0]==1&&done[2]==1&&done[1]==0);
    assert(ipTx==2&&ipDrops==1&&list[1].loss==1);
}
