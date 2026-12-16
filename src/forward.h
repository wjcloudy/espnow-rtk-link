#pragma once
namespace forwards {
constexpr unsigned slots=4;
struct Rule {
    uint16_t outside,inside;
    uint8_t proto,host;
    // Top two bits address an extra rover without changing the stored profile
    // or the size of the signed WAN report. Legacy rules are always slot zero.
    unsigned slot()const{return proto>>6;}
    uint8_t transport()const{return proto&63;}
    unsigned subnet()const{return slot()?5+slot():4;}
    bool valid()const{
        if(!proto)return !outside&&!inside&&!host;
#if !RANGE_N16R8
        if(slot())return false;
#endif
        return (transport()==6||transport()==17)&&outside>=1024&&outside<=49151&&outside!=5090&&
            inside&&host>=1&&host<=253&&(host!=1||(proto==6&&inside==443));
    }
};
struct Rules {
    Rule list[slots];
    bool valid()const{
        for(unsigned i=0;i<slots;i++){
            const Rule& a=list[i];
            if(!a.valid())return false;
            if(!a.proto)continue;
            for(unsigned j=0;j<i;j++){
                const Rule& b=list[j];
                if(a.transport()==b.transport()&&(a.outside==b.outside||
                  (a.slot()==b.slot()&&a.host==b.host&&a.inside==b.inside)))return false;
            }
        }
        return true;
    }
};
inline bool parse(const char *s,uint8_t &slot,Rule &out){
    unsigned values[5]{};
    for(unsigned i=0;i<5;i++){
        if(*s<'0'||*s>'9')return false;
        do{
            values[i]=values[i]*10+(*s++-'0');
            if(values[i]>65535)return false;
        }while(*s>='0'&&*s<='9');
        if(i==4?*s!=0:*s++!=' ')return false;
    }
    if(!values[0]||values[0]>slots||values[1]>255||values[3]>255)return false;
    slot=values[0];
    out={uint16_t(values[2]),uint16_t(values[4]),uint8_t(values[1]),uint8_t(values[3])};
    return out.valid();
}
inline bool viaRadio(bool base,bool sharing,uint8_t a,uint8_t b,uint8_t c,uint8_t d){
    if(a==192&&b==168){
        if(c==(base?5:4))return false;
        if(c==(base?4:5))return d!=0&&d!=255;
    }
    // Keep DHCP, multicast, link-local and loopback on their usual paths.
    return !base&&sharing&&a&&a<224&&a!=127&&!(a==169&&b==254);
}
inline bool local(uint32_t src,uint32_t addr,uint32_t mask){
    return addr&&mask&&((src&mask)==(addr&mask));
}
}
