#include <cassert>
#include <cstdint>
#include "../src/wifi_rate.h"
int main(){
    WifiRateTrial t;
    t.reset(255);assert(!t.saved&&!t.active());
    assert(!t.begin(1,0,10)&&!t.begin(0,0,10));
    assert(t.begin(11,5,10)&&!t.begin(54,5,11));
    t.confirmed(0,1509);t.confirmed(1,2000);t.confirmed(2,2000);t.confirmed(3,2000);
    assert(!t.complete()&&!t.expired(30009));
    t.confirmed(0,3000);assert(t.complete());
    t.reset(t.target);assert(t.saved==11&&!t.active());
    assert(t.begin(54,1,UINT32_MAX-1000));
    t.confirmed(0,6000);assert(!t.complete()&&t.expired(29000));
    t.reset(t.saved);assert(t.target==11);
    assert(t.begin(0,0,0));t.confirmed(0,1800);assert(t.complete());
    for(unsigned r=0;r<256;r++)if(t.valid(r))assert(t.decode(t.code(r))==r);
}
