#pragma once
// The AP advertises a common rate set. Both directions can fall back within it.
// Keep the saved setting until every registered station returns fresh traffic.
struct WifiRateTrial {
    unsigned saved=0,target=0;
    uint32_t expected=0,heard=0,started=0;
    static constexpr bool valid(unsigned rate){return rate==0||rate==11||rate==54;}
    static constexpr unsigned code(unsigned rate){return rate==11?1:rate==54?2:0;}
    static constexpr unsigned decode(unsigned id){return id==1?11:id==2?54:0;}
    bool active()const{return expected!=0;}
    void reset(unsigned rate){target=saved=valid(rate)?rate:0;expected=heard=0;}
    bool begin(unsigned rate,unsigned mask,uint32_t now){
        if(!valid(rate)||active()||rate==saved)return false;
        target=rate;expected=(mask<<1)|1u;heard=0;started=now;
        return true;
    }
    void confirmed(unsigned slot,uint32_t now){
        if(active()&&slot<4&&now-started>=1500)heard|=1u<<slot;
    }
    bool complete()const{return active()&&(heard&expected)==expected;}
    bool expired(uint32_t now)const{return active()&&now-started>=30000;}
};
