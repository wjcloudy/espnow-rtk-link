#include <cassert>
#include "../src/ip_fragments.h"
#include "../src/button.h"
int main(){
    assert(checkButtonTiming());
    BootHold b;
    b.sample(true,false,UINT32_MAX-100);
    assert(b.sample(false,false,9900)==BootHold::Reset);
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
    p[0]=0x4f;p[2]=0;p[3]=20;
    assert(f.add(1,0,20,p,20,0)==f.Invalid);
    p[0]=0x45;
    assert(f.add(2,0,20,p,20,0)==f.Complete);
}
