#include <algorithm>
#include <cassert>
#include <cstdint>
#include "../src/pacer.h"

int main(){
    assert(!TestPacer::passes(0,0));
    assert(!TestPacer::passes(1000,999));
    assert(TestPacer::passes(1001,1000));
    assert(!TestPacer::passes(UINT32_MAX,0));
    assert(!TestPacer::passes(3,4));
    TestPacer p(230,800);
    assert(p.floorUs==2300);
    assert(p.ready(0,0));
    p.last=UINT32_MAX-99;
    assert(!p.ready(2199,1));
    assert(p.ready(2200,1));
    assert(!p.ready(2200,8));
    assert(p.ready(15900,8));
    p.progress(4,4,8);
    assert(p.ready(2200,8));
    p.progress(7,8,8);
    p.progress(9,9,8);
    assert(p.ack==4);
    p.progress(8,7,8);
    assert(p.period>p.floorUs&&p.missing==1);
    auto slowed=p.period;
    p.progress(8,7,8);
    assert(p.period==slowed);
    for(unsigned i=12;i<2000;i+=4)p.progress(i,i-1,i);
    assert(p.period==p.floorUs);
    TestPacer low(230,10);
    low.slow();
    assert(low.period==184000);
    TestPacer fast(230,0);
    assert(fast.ready(1,7)&&!fast.ready(1,8));
}
