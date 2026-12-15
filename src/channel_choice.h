#pragma once
#include <stdint.h>

// A manual join authorizes only the selected channel. On reconnect prefer a
// same-channel AP even if another mesh node advertises a stronger signal.
struct ChannelChoice {
    unsigned current,requested;
    int index=-1,signal=-200;
    unsigned selected=0;
    bool unsupported=false;
    void consider(int i,unsigned channel,int rssi,bool personal){
        if(!channel||channel>11||(requested&&channel!=requested))return;
        if(!personal){unsupported=true;return;}
        if(index>=0){
            if(selected==current && channel!=current)return;
            if((selected==current)==(channel==current) && signal>=rssi)return;
        }
        selected=channel;index=i;signal=rssi;
    }
};
