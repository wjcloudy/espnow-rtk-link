#include "../src/usb_routes.h"
#include <cassert>
#include <initializer_list>

int main(){
    for(bool base:{false,true}){
        uint8_t p[300]={2};
        const uint8_t options[]={99,130,83,99,53,1,5,1,4,255,255,255,0,
           3,4,192,168,4,1,6,4,192,168,4,1,51,4,0,0,0,90,255};
        memcpy(p+236,options,sizeof(options));
        if(!base){
            uint8_t shared[300],server[]={192,168,1,53};
            uint32_t dns;memcpy(&dns,server,4);
            memcpy(shared,p,sizeof(p));
            for(int i=0;i<2;i++){
                assert(usb_routes::configure(shared,sizeof(shared),false,dns));
                const uint8_t want[]={3,4,192,168,4,1,6,4,192,168,1,53,255};
                assert(!memcmp(shared+255,want,sizeof(want)));
            }
        }
        assert(usb_routes::configure(p,sizeof(p),base));
        const uint8_t expected[]={53,1,5,1,4,255,255,255,0,51,4,0,0,0,90,
            121,8,24,192,168,uint8_t(base?4:5),192,168,uint8_t(base?5:4),1,255};
        assert(!memcmp(p+240,expected,sizeof(expected)));
        assert(usb_routes::configure(p,sizeof(p),base));
        assert(!memcmp(p+240,expected,sizeof(expected)));
        for(unsigned i=0;i<240+sizeof(expected);++i){
            uint8_t copy[300];
            memcpy(copy,p,sizeof(copy));
            assert(!usb_routes::configure(copy,i,base));
        }
        uint8_t extra[300];memcpy(extra,p,sizeof(extra));
        assert(usb_routes::configure(extra,sizeof(extra),base,0,7,7));
        if(base){
            assert(extra[256]==32&&extra[289]==255);
            for(int j=0;j<3;j++)assert(extra[268+j*8]==6+j);
        }else assert(extra[263]==7);
        p[241]=255;
        assert(!usb_routes::configure(p,sizeof(p),base));
        p[0]=1;
        assert(!usb_routes::configure(p,sizeof(p),base));
    }
}
