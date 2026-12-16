#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace usb_routes {
// DHCP options 3 (router) and 6 (DNS) default to the board on ESP-IDF.
// On isolated USB links replace them with one RFC 3442 route, option 121.
// Keep BOOTP, client addressing, lease time and server ID unchanged.
// A shared rover instead advertises itself as router and hands out the
// upstream resolver in network byte order. Never advertise a local DNS proxy.
inline bool configure(uint8_t* msg,size_t size,bool base,uint32_t dns=0,uint8_t net=4,uint8_t peers=0){
    constexpr size_t options=240;
    if(size<=options||msg[0]!=2||msg[236]!=99||msg[237]!=130||msg[238]!=83||msg[239]!=99)return false;
    size_t out=options;
    bool offer=false;
    for(size_t i=options;i<size;){
        uint8_t code=msg[i];
        if(code==255){
            if(offer&&!base&&dns){
                const uint8_t gateway[]={3,4,192,168,net,1,6,4};
                if(size-out<sizeof(gateway)+5)return false;
                memcpy(msg+out,gateway,sizeof(gateway));out+=sizeof(gateway);
                memcpy(msg+out,&dns,4);out+=4;
            }else if(offer){
                const uint8_t route[]={121,8,24,192,168,uint8_t(base?4:5),192,168,uint8_t(base?5:net),1};
                if(size-out<sizeof(route)+1)return false;
                memcpy(msg+out,route,sizeof(route));
                out+=sizeof(route);
                size_t length=out-sizeof(route)+1;
                if(base)for(unsigned i=0;i<3;i++)if(peers&(1u<<i)){
                    if(size-out<9)break; // Keep the primary lease on short DHCP buffers.
                    memcpy(msg+out,route+2,8);msg[out+3]=uint8_t(6+i);msg[length]+=8;out+=8;
                }
            }
            msg[out++]=255;
            memset(msg+out,0,size-out);
            return true;
        }
        if(!code){++i;continue;}
        if(i+1>=size)return false;
        size_t n=2u+msg[i+1];
        if(n>size-i)return false;
        if(code==53&&n==3)offer=msg[i+2]==2||msg[i+2]==5;
        if(code!=3&&code!=6&&code!=121){
            if(out!=i)memmove(msg+out,msg+i,n);
            out+=n;
        }
        i+=n;
    }
    return false;
}
}
