#include <cassert>
#include <cstdint>
#include "../src/wifi_session.h"
int main(){
    WifiWindow first{},second{};
    assert(!first.accept(1,0,1));
    first.challenge=54;
    second.challenge=88;
    assert(first.accept(11,54,1));
    assert(!first.accept(11,54,1));
    assert(first.accept(11,54,3));
    assert(!first.accept(11,54,2));
    assert(!second.accept(11,54,4));
    assert(!first.accept(20,54,4));
    assert(second.accept(20,88,1));
    first={};first.challenge=77;
    assert(!first.accept(11,54,6));
    assert(first.accept(22,77,1));
    WifiTransition t;
    t.begin(5); // Primary plus slots two and four, leaving a gap
    assert(t.saving&&!t.ready()&&!t.complete());
    t.heard=5;assert(!t.ready());
    t.heard=13;assert(!t.ready()); // Wrong extra slot cannot satisfy the roster
    t.heard=11;assert(t.ready()&&!t.complete());
    t.saved=9;assert(!t.complete());
    t.saved=11;assert(t.complete());
    t.begin(0);assert(!t.ready()&&!t.complete());
    t.heard=t.saved=1;
    assert(t.ready()&&t.complete());
}
