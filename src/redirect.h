#pragma once
#include <lwip/api.h>

// Loop-owned, bounded HTTP redirect only. Use netconn so neither the
// listener nor a slow browser occupies a socket slot used by RTCM or TLS.
namespace redirector {
static netconn *listener=nullptr,*client=nullptr;
static uint32_t nextPoll,deadline,tail;
static char prefix[6];
static unsigned length;
static bool base;

inline void release(netconn *&c){
    if(c){netconn_delete(c);c=nullptr;}
}
inline void stop(){
    release(client);release(listener);
}
inline bool start(bool recovery){
    base=recovery;
    ip_addr_t addr;
    IP_ADDR4(&addr,192,168,(base?5:roverNet),1);
    listener=netconn_new(NETCONN_TCP);
    if(!listener)return false;
    if(netconn_bind(listener,&addr,80)!=ERR_OK ||
       netconn_listen_with_backlog(listener,2)!=ERR_OK){
        stop();return false;
    }
    netconn_set_nonblocking(listener,true);
    nextPoll=millis();
    return true;
}
inline void reply(){
    // Never reflect the supplied Host, path, query or any credentials.
    bool browse=!memcmp(prefix,"GET /",5)||!memcmp(prefix,"HEAD /",6);
    char response[192];
    int n=snprintf(response,sizeof(response),
        "HTTP/1.1 %s\r\nCache-Control: no-store\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
        !browse?"405 Method Not Allowed\r\nAllow: GET, HEAD":
        base?"302 Found\r\nLocation: https://192.168.5.1/":
             "302 Found\r\nLocation: https://192.168.4.1/");
    char* dest=strstr(response,"192.168.4.1");
    if(dest)dest[8]=char('0'+roverNet);
    size_t sent=0;
    netconn_write_partly(client,response,n,NETCONN_COPY|NETCONN_DONTBLOCK,&sent);
}
inline void tick(){
    if(!listener)return;
    uint32_t now=millis();
    if(int32_t(now-nextPoll)<0)return;
    nextPoll=now+15;
    if(!client){
        if(netconn_accept(listener,&client)!=ERR_OK)return;
        netconn_set_nonblocking(client,true);
        deadline=now+1500;
        length=tail=0;
    }
    if(int32_t(now-deadline)>=0){release(client);return;}
    pbuf *data=nullptr;
    err_t rc=netconn_recv_tcp_pbuf(client,&data);
    if(rc==ERR_WOULDBLOCK)return;
    if(rc!=ERR_OK){release(client);return;}
    bool complete=false;
    for(auto p=data;p&&!complete&&length<4096;p=p->next){
        auto bytes=static_cast<const uint8_t*>(p->payload);
        for(unsigned i=0;i<p->len&&length<4096;i++){
            if(length<sizeof(prefix))prefix[length]=bytes[i];
            ++length;
            tail=(tail<<8)|bytes[i];
            if(tail==0x0d0a0d0a){complete=true;break;}
        }
    }
    pbuf_free(data);
    if(complete&&length>=sizeof(prefix))reply();
    if(complete||length>=4096)release(client);
}
}
