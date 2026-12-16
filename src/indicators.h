#pragma once
#include <stdint.h>
namespace indicator {
// Keep numeric values stable across firmware, NVS and companion apps.
enum Mode : uint8_t { Off, Ping, Signal, Services, Corrections, Fix, Used, Observed, Traffic };
struct Config {
    uint16_t level;
    uint8_t pin,pwm,rgb,order;
    bool valid() const {return level<=1000&&pwm<=Traffic&&rgb<=Traffic&&order<6;}
};
struct Overlay {
    uint16_t level;
    uint8_t mode; // 0 off, 1 confirmed ping, 2 any accepted packet
    bool valid() const {return level<=1000&&mode<=2;}
};
struct Flash {
    bool active=false;
    uint32_t last=0;
    void trigger(uint32_t now){
        if(!active||now-last>=250){last=now;active=true;}
    }
    bool lit(uint32_t now){
        if(now-last>=250)active=false;
        return active&&now-last<90;
    }
};
struct Report {
    Config config;
    int16_t fix,used,observed,signal;
    uint8_t services,age;
};
constexpr uint32_t red=0xff0000,amber=0xff6000,green=0x00ff00,blue=0x0040ff,
                   cyan=0x00ffff,purple=0x9900ff,white=0xffffff;
// Extract only quality and satellites used. Skip time, coordinates and other
// fields in place. Accept a sentence only after both checksum digits match.
struct Gga {
    uint32_t when=0;
    int fix=-1,used=-1;
    unsigned length=0,field=0,digits=0,check=0,part=0,quality=0,sats=0;
    static int hex(unsigned c){
        if(c>='0'&&c<='9')return c-'0';
        c|=32;
        return c>='a'&&c<='f'?int(c-'a'+10):-1;
    }
    void feed(uint8_t c,uint32_t now){
        if(c=='$'){length=1;field=digits=check=part=quality=sats=0;return;}
        if(!length)return;
        if(length++>150||c<32||c>126){length=0;return;}
        if(part){
            int h=hex(c);
            if(h<0||unsigned(h)!=(part==1?check>>4:check&15)){length=0;return;}
            if(++part==3){when=now;fix=quality;used=sats;length=0;}
            return;
        }
        if(c=='*'){if(field>=8)part=1;else length=0;return;}
        check^=c;
        if(c==','){
            if((field==0&&digits!=5)||(field==6&&digits!=1)||(field==7&&!digits)){length=0;return;}
            field++;digits=0;return;
        }
        if(field==0){
            if(digits>=5||(digits<2?(c<'A'||c>'Z'):c!="GGA"[digits-2])){length=0;return;}
        }else if(field==6||field==7){
            if(c<'0'||c>'9'||digits>=(field==6?1u:3u)){length=0;return;}
            auto& value=field==6?quality:sats;
            value=value*10+c-'0';
        }
        digits++;
    }
    bool fresh(uint32_t now) const {return fix>=0&&now-when<5000;}
};
struct Output {uint32_t color;unsigned bars;};
inline Output render(unsigned mode,const Report& r,bool pulse,bool traffic){
    const Output dark{0,0},lost{red,1},fair{amber,2},good{green,3};
    switch(mode){
    case Ping:return pulse?Output{green,4}:dark;
    case Signal:{
        if(!r.signal)return dark;
        // Sweep the colour wheel through yellow. Keep PWM bars independent.
        unsigned t=r.signal<=-95?0:r.signal>=-55?40:r.signal+95;
        unsigned redPart=t<=20?255:(40-t)*255/20;
        unsigned greenPart=t>=20?255:t*255/20;
        return {(redPart<<16)|(greenPart<<8),r.signal<-85?1u:r.signal<-70?2u:3u};
    }
    case Services:
        if(r.services&4)return {purple,4};
        if(!r.signal)return lost;
        return r.services==3?Output{cyan,3}:r.services==2?Output{blue,2}:r.services==1?good:Output{white,1};
    case Corrections:return r.age==255?dark:r.age>=5?lost:r.age>=2?fair:good;
    case Fix:return r.fix<0?dark:r.fix==4?good:r.fix==5?fair:
        (r.fix==1||r.fix==2)?Output{blue,1}:lost;
    case Used:case Observed:{
        int n=mode==Used?r.used:r.observed;
        return n<0?dark:n<6?lost:n<12?fair:good;
    }
    case Traffic:return traffic?Output{blue,4}:dark;
    default:return dark;
    }
}
inline uint32_t updateColor(uint32_t now){return now%200<100?purple:0;}
inline bool lit(Output o,uint32_t now){
    // A single-colour indicator shows one to three short flashes per 2 s.
    unsigned t=now%2000;
    return o.bars==4||(t<o.bars*280&&t%280<110);
}
inline uint8_t scale(uint8_t c,unsigned level){
    if(!level||!c)return 0;
    unsigned v=(c*level+500)/1000;
    return v?v:1;
}
}
