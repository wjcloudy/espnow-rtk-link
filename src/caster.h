// Fixed-base NTRIP server. All connections are owned by loop(), never the radio callback.
// netconn leaves the small BSD socket pool free for HTTPS and GPS/echo clients.
namespace caster {
struct Config {char mount[33],user[25],proof[89];};
Config cfg{};
netconn* listener=nullptr;
struct Client {
    netconn* conn;
    uint32_t until;
    bool streaming;
    unsigned used;
    char request[1025];
};
Client* clients=nullptr;
constexpr unsigned capacity=4;
unsigned streams=0,frames=0,drops=0;
uint32_t retry=0;
bool validField(const char* s,size_t min,size_t max){
    size_t n=strlen(s);
    return n>=min&&n<=max&&strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")==n;
}
bool credentials(Config& next,const char* mount,const char* user,const char* pass){
    if(!validField(mount,1,32)||!validField(user,1,24)||strlen(pass)<10||strlen(pass)>63)return false;
    for(auto p=pass;*p;p++)if(*p<33||*p>126)return false;
    strcpy(next.mount,mount);strcpy(next.user,user);
    char plain[90];uint8_t enc[128];size_t n=0;
    int size=snprintf(plain,sizeof(plain),"%s:%s",user,pass);
    if(mbedtls_base64_encode(enc,sizeof(enc),&n,(const uint8_t*)plain,size))return false;
    return mbedtls_sha256(enc,n,(uint8_t*)next.proof,0)==0;
}
void closeClient(Client& c){
    if(c.conn)netconn_delete(c.conn);
    c={};
}
void stop(){
    if(listener)netconn_delete(listener);
    listener=nullptr;
    if(clients)for(unsigned i=0;i<capacity;i++)closeClient(clients[i]);
    streams=0;retry=0;
}
bool write(Client& c,const void* buf,size_t len){
    size_t sent=0;
    return netconn_write_partly(c.conn,buf,len,NETCONN_COPY|NETCONN_DONTBLOCK,&sent)==ERR_OK&&sent==len;
}
void publish(const uint8_t* buf,unsigned n){
    if(!listener)return;
    for(unsigned i=0;i<capacity;i++){
        auto& c=clients[i];
        if(c.streaming){
            if(write(c,buf,n))frames++;
            else{drops++;closeClient(c);} // Never let a slow caster consumer delay RTCM.
        }
    }
}
#include "ntrip_request.h"
bool allowed(netconn* conn){
    ip_addr_t addr;uint16_t port;
    if(netconn_peer(conn,&addr,&port)!=ERR_OK||!IP_IS_V4(&addr))return false;
    uint32_t a=ip4_addr_get_u32(ip_2_ip4(&addr));
    if(uplink&&forwards::local(a,uint32_t(WiFi.localIP()),uint32_t(WiFi.subnetMask())))return true;
    uint32_t net=ntohl(a)>>8;
    return net==0xc0a805u||(tunnelActive&&fieldNet(net));
}
void tick(){
    if(!master||!cfg.mount[0]||setupAP)return;
    if(!listener){
        if(!due(retry))return;
        retry=millis()+6000;
        if(!clients)clients=(Client*)ps_calloc(capacity,sizeof(Client));
        if(!clients)return;
        listener=netconn_new(NETCONN_TCP);
        if(!listener)return;
        if(netconn_bind(listener,IP_ADDR_ANY,2101)!=ERR_OK||netconn_listen_with_backlog(listener,capacity)!=ERR_OK){
            netconn_delete(listener);listener=nullptr;return;
        }
        netconn_set_nonblocking(listener,true);
    }
    netconn* incoming=nullptr;
    if(netconn_accept(listener,&incoming)==ERR_OK){
        netconn_set_nonblocking(incoming,true);
        if(allowed(incoming))for(unsigned i=0;i<capacity;i++)if(!clients[i].conn){
            clients[i].conn=incoming;clients[i].until=millis()+5000;incoming=nullptr;break;
        }
        if(incoming)netconn_delete(incoming);
    }
    streams=0;
    for(unsigned i=0;i<capacity;i++){
        auto& c=clients[i];
        if(!c.conn)continue;
        if(!c.streaming&&due(c.until)){closeClient(c);continue;}
        netbuf* buf=nullptr;
        err_t err=netconn_recv(c.conn,&buf);
        if(err==ERR_OK&&buf){
            if(!c.streaming){
                unsigned n=netbuf_len(buf);
                if(n+c.used>=sizeof(c.request)){netbuf_delete(buf);closeClient(c);continue;}
                netbuf_copy(buf,c.request+c.used,n);c.used+=n;
                if(strstr(c.request,"\r\n\r\n")){
                    c.streaming=handle(c);
                    memset(c.request,0,sizeof(c.request));
                    if(!c.streaming)closeClient(c);
                }
            } // Consume optional GGA without reflecting it to the base GNSS.
            netbuf_delete(buf);
        }else if(err!=ERR_WOULDBLOCK){closeClient(c);continue;}
        if(c.streaming)streams++;
    }
}
}
