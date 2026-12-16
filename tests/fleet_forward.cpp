#include <cassert>
#include <cstdint>
#define RANGE_N16R8 1
#include "../src/forward.h"
int main(){
    forwards::Rules r{};
    r.list[0]={8080,80,6,20};
    r.list[1]={8081,80,70,20};
    r.list[2]={8081,80,145,20};
    r.list[3]={8082,80,198,20};
    assert(r.valid()&&r.list[0].subnet()==4&&r.list[1].subnet()==6&&r.list[2].subnet()==7&&r.list[3].subnet()==8);
    assert(r.list[1].transport()==6&&r.list[2].transport()==17);
    r.list[1].outside=8080;assert(!r.valid());
    r.list[1].outside=8081;r.list[1].host=1;assert(!r.valid());
    r.list[1].host=20;r.list[1].proto=6;assert(!r.valid());
}
