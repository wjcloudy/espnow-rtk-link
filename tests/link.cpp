#include <cassert>
#include "../src/ip_fragments.h"
#include "../src/button.h"
#include "../src/field_policy.h"
int main(){
    assert(checkButtonTiming());
    BootHold b;
    b.sample(true,false,UINT32_MAX-100);
    assert(b.sample(false,false,9900)==BootHold::Reset);
    using namespace fieldPolicy;
    assert(!remoteBusy(8,false,true)&&remoteBusy(2,false,true));
    assert(remoteBusy(8,true,true));
    assert(allowedInTunnel(1)&&allowedInTunnel(4)&&allowedInTunnel(5)&&!allowedInTunnel(3));
    assert(!allowRoute(true,true)&&allowRoute(false,true)&&allowRoute(true,false));
    IpFragments f;
    uint8_t p[1500]={0x45,0,0x05,0xdc};
    for(unsigned i=20;i<1500;i++)p[i]=i;
    for(unsigned i=0;i<1456;i+=208)
        assert(f.add(0,i,1500,p+i,208,UINT32_MAX-100)==f.More);
    assert(f.add(0,1456,1500,p+1456,44,200)==f.Complete);
    assert(!memcmp(f.bytes,p,sizeof p));
    assert(f.add(0,1456,1500,p+1456,44,201)==f.Invalid);
    assert(f.add(1,0,1501,p,20,0)==f.Invalid);
    assert(f.add(1,0,1500,p,0,0)==f.Invalid);
    assert(f.add(1,UINT32_MAX,1500,p,2,0)==f.Invalid);
    for(int i=0;i<4;i++){
        assert(f.add(1,0,1500,p,208,10)==f.More);
        assert(f.add(i==0?2:1,i==1?207:208,i==2?1499:1500,p+208,208,i==3?2511:20)==f.Invalid);
    }
    // Simulate a busy radio at every low cap including millis() wrap.
    for(unsigned cap=1;cap<=6;cap++){
        uint32_t now=UINT32_MAX-900;
        for(unsigned offset=0;offset<1500;offset+=208){
            unsigned size=offset==1456?44:208;
            assert(f.add(2,offset,1500,p+offset,size,now)==(size==44?f.Complete:f.More));
            now+=(208*8+cap-1)/cap+400;
        }
        assert(!memcmp(f.bytes,p,sizeof p));
    }
    for(unsigned i=0;i<10;i++)
        assert(f.add(3,i,1500,p+i,1,i*2400)==(i==9?f.Invalid:f.More));
    p[0]=0x4f;p[2]=0;p[3]=20;
    assert(f.add(1,0,20,p,20,0)==f.Invalid);
    p[0]=0x45;
    assert(f.add(2,0,20,p,20,0)==f.Complete);
}
