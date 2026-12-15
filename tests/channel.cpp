#include "../src/channel_choice.h"
#include <cassert>
int main(){
    ChannelChoice mesh{6,0};
    mesh.consider(1,11,-30,true);
    mesh.consider(2,6,-70,true);
    mesh.consider(3,1,-25,true);
    assert(mesh.index==2);
    ChannelChoice moved{6,0};
    moved.consider(1,6,-10,false);
    moved.consider(2,13,-20,true);
    moved.consider(3,11,-65,true);
    moved.consider(4,1,-52,true);
    assert(moved.selected==1 && moved.index==4 && moved.unsupported);
    ChannelChoice manual{6,11};
    manual.consider(1,6,-25,true);
    assert(manual.index==-1);
    manual.consider(2,11,-60,true);
    assert(manual.index==2);
}
