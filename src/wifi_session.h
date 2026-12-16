// A reboot must not make an old packet valid again. Each direction has
// its own volatile challenge, random transmitter ID and sequence window.
struct WifiWindow {
    uint64_t challenge=0,remote=0;
    uint32_t received=0;
    bool accept(uint64_t sender,uint64_t response,uint32_t seq){
        if(!sender||!response||!challenge||response!=challenge||!seq)return false;
        if(remote&&sender!=remote)return false;
        if(seq<=received)return false;
        received=seq;remote=sender;return true;
    }
};
struct WifiTransition {
    uint32_t expected=0,heard=0,saved=0;
    bool saving=false,returning=false;
    void begin(uint32_t roster){
        expected=(roster<<1)|1u;heard=saved=0;saving=true;returning=false;
    }
    bool ready()const{return expected&&(heard&expected)==expected;}
    bool complete()const{return expected&&(saved&expected)==expected;}
};
