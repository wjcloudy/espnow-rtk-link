#include <cassert>
#include <string>
#include "../src/indicators.h"
#define CONFIG_IDF_TARGET_ESP32S3 1
#include "../src/pins.h"
using namespace indicator;
int main(){
    assert(boardPreset({16,17,2},48)&&boardPreset({16,17,2},38)&&boardPreset({16,17,2},0));
    assert(!boardPreset({4,5,2},48)&&!boardPreset({16,17,2},17)&&!boardPreset({16,17,2},304));
    Flash f;
    f.trigger(UINT32_MAX-40);
    assert(f.lit(48)&&!f.lit(49));
    f.trigger(110);assert(!f.lit(110));
    f.trigger(209);assert(f.lit(209)&&!f.lit(459));
    Config c{1000,48,0,2,5};
    assert(c.valid());c.order=6;assert(!c.valid());
    Overlay extra{1000,2};
    assert(extra.valid());extra.mode=7;assert(extra.valid());extra.mode=8;assert(!extra.valid());
    Report ex{};ex.used=16;ex.signal=-55;ex.services=3;ex.fix=4;ex.age=0;
    assert(satBars(ex)==4&&pixel(FixCount,ex,false,false,0,960)==0);
    assert(pixel(FixCount,ex,false,false,0,1280)==green);
    assert(pixel(LinkServices,ex,false,false,0,640)==0);
    assert(pixel(LinkServices,ex,false,false,0,960)==green);
    assert(accent(7,ex,false,0,960)==white&&accent(7,ex,false,0,1280)==0);
    assert(accent(6,ex,false,cyan,18)==cyan&&accent(4,ex,true,0,1)==green);
    ex.age=5;assert(pixel(FixAge,ex,false,false,0,0)==red);
    assert(pixel(FixAge,ex,false,false,0,800)==0);
    ex.fix=5;assert(pixel(LinkFix,ex,false,false,0,3300)==amber);
    c.order=0;c.rgb=LinkFix;assert(c.valid());c.rgb=14;assert(!c.valid());
    extra={1001,1};assert(!extra.valid());
    Gga g;
    auto feed=[&](std::string s,uint32_t now,bool corrupt=false){
        unsigned crc=0;
        for(auto c:s)crc^=c;
        if(corrupt)crc^=1;
        const char* hex="0123456789ABCDEF";
        for(auto c:"$"+s+"*"+hex[crc>>4]+hex[crc&15]+"\r\n")g.feed(c,now);
    };
    feed("GNGGA,,,,,,4,18,1.0,,,,,,",100,true);
    assert(!g.fresh(101));
    feed("GNGGA,,,,,,4,18,1.0,,,,,,",200);
    assert(g.fresh(201)&&g.fix==4&&g.used==18);
    feed("GPGGA,,,,,,5,07,,,,,,,",300,true);
    feed("GPGGA,,,,,,x,05,,,,,,,",350);
    feed("GPRMC,,,,,,0,00,,,,,,,",380);
    assert(g.fix==4&&g.used==18&&!g.fresh(5200));
    feed("GPGGA,,,,,,5,07,,,,,,,",UINT32_MAX-400);
    assert(g.fix==5&&g.used==7&&g.fresh(100)&&!g.fresh(5000));
    feed("GPGGA,,,,,,0,00,,,,,,,",6500);
    assert(g.fix==0&&g.used==0);
    Report r{{50,48,Ping,Signal,0},4,17,8,-69,3,0};
    auto color=[&](unsigned mode){return render(mode,r,false,false).color;};
    assert(!color(Off)&&!color(Ping)&&!color(Traffic));
    assert(render(Ping,r,true,false).color==green&&render(Traffic,r,false,true).color==blue);
    assert(updateColor(0)==purple&&updateColor(99)==purple&&!updateColor(100)&&updateColor(200)==purple);
    for(int db=-100;db<=-50;db++){
        r.signal=db;
        auto a=color(Signal);
        if(db<=-95)assert(a==red);
        if(db>=-55)assert(a==green);
        if(db==-75)assert(a==0xffff00);
        if(db>=-95&&db<-55){
            ++r.signal;
            auto b=color(Signal);
            assert(a!=b&&(a>>16)>=(b>>16)&&(a&0xff00)<=(b&0xff00));
        }
    }
    assert(color(Signal)==green&&color(Services)==cyan&&color(Corrections)==green);
    assert(color(Used)==green&&color(Observed)==amber&&color(Fix)==green);
    r.age=2;r.signal=-85;r.fix=5;
    assert(color(Corrections)==amber&&render(Signal,r,false,false).bars==2&&color(Fix)==amber);
    r.age=5;r.signal=-86;r.fix=0;
    assert(color(Corrections)==red&&render(Signal,r,false,false).bars==1&&color(Fix)==red);
    r.age=255;r.signal=0;r.fix=r.used=r.observed=-1;
    assert(!color(Corrections)&&!color(Signal)&&!color(Fix)&&!color(Used)&&!color(Observed));
    assert(lit({green,3},560)&&!lit({green,2},560)&&!lit({green,3},680));
    assert(!scale(255,0)&&scale(255,1)==1&&scale(255,50)==13&&scale(255,1000)==255);
    assert(r.config.valid());r.config.level=1001;assert(!r.config.valid());
}
