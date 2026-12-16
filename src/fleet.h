// Additional receivers have their own ESP-NOW security context, liveness,
// lwIP interface, fragment assembly, IP queue and RTCM deadline queue.
// Slot zero remains the original management/paired OTA peer.
namespace fleet {
struct Peer {
    netif nic{};
    QueueHandle_t ip=nullptr;
    Datagram* tx=nullptr;
    IpFragments rx{};
    uint16_t offset=0;
    uint8_t failures=0;
    uint32_t pkt=0,txCount=0,rxCount=0,loss=0;
    uint32_t ping=0,sentAt=0,last=0,announce=0,reported=0,lease=0,ask=0,boot=0;
    int signal=0,downlink=0;
    uint16_t revision=0;
    unsigned acks=0,expired=0,head=0,depth=0,serial=0,ack=0;
    corrections::Stats stats{};
    corrections::Frame queue[24]{};
    bool fresh()const{return last&&millis()-last<5000;}
    bool ready()const{return fresh()&&reported&&millis()-reported<4500&&stats.config==corrections::local.config;}
    bool active()const{return lease&&millis()-lease<13000;}
};
Peer* list=nullptr;
struct Registry {uint8_t mac[extra][6];uint16_t port[extra];};
Registry registry{};
bool reserved(uint16_t port){
    if(caster::cfg.mount[0]&&port==2101)return true;
    for(auto p:registry.port)if(p==port)return true;
    return false;
}
bool used(int i){return mask.load()&(1u<<i);}
#include "group_rtcm.h"
void installRate(esp_now_rate_config_t* cfg){
    if(mask)groupReady=esp_now_set_peer_rate_config(all,cfg)==ESP_OK;
    for(int i=0;i<extra;i++)if(used(i))esp_now_set_peer_rate_config(members[i].mac,cfg);
}
bool derive(const uint8_t* mac,int index,const char* label,uint8_t* dst,unsigned len){
    uint8_t value[32];char name[80];
    int n=snprintf(name,sizeof(name),"RangePair/%s/%d/%02x%02x%02x%02x%02x%02x",label,index+2,
        mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    if(mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),authKey,32,(uint8_t*)name,n,value))return false;
    memcpy(dst,value,len);return true;
}
bool add(int i){
    auto& key=members[i];
    memcpy(key.mac,registry.mac[i],6);
    if(!derive(key.mac,i,"auth",key.auth,32)||!derive(key.mac,i,"lmk",key.lmk,16))return false;
    esp_now_peer_info_t info{};
    memcpy(info.peer_addr,key.mac,6);memcpy(info.lmk,key.lmk,16);
    info.ifidx=WIFI_IF_STA;info.encrypt=true;
    if(esp_now_add_peer(&info)!=ESP_OK)return false;
    mask.fetch_or(1u<<i);usbPeerMask=mask.load();return true;
}
netif* interfaceFor(uint8_t net){
    if(net==4)return &air;
    return net>=6&&net<=8&&used(net-6)?&list[net-6].nic:nullptr;
}
bool hasLease(){
    for(int i=0;i<extra;i++)if(used(i)&&list[i].active())return true;
    return false;
}
bool fromField(const uint8_t* b){
    return fromLan(b,4)||fromLan(b,6)||fromLan(b,7)||fromLan(b,8);
}
err_t output(netif* n,pbuf* p,const ip4_addr_t*){
    int i=int(uintptr_t(n->state))-1;
    if(!tunnelActive||!encrypted||i<0||i>=extra||!used(i)||!list[i].ip||p->tot_len<20||p->tot_len>1500)return ERR_RTE;
    auto& a=list[i];
    Datagram* d=(Datagram*)ps_malloc(sizeof(Datagram));
    if(!d)return ERR_MEM;
    d->size=p->tot_len;
    if(pbuf_copy_partial(p,d->bytes,d->size,0)!=d->size||!fromLan(d->bytes+16,i+6)||
       fromField(d->bytes+12)||(!shared&&!fromLan(d->bytes+12,5))||
       (d->bytes[19]!=1&&uxQueueSpacesAvailable(a.ip)<=4)||!xQueueSend(a.ip,&d,0)){
        free(d);ipDrops++;return ERR_RTE;
    }
    return ERR_OK;
}
err_t init(netif* n){airInit(n);n->name[1]='x';n->output=output;return ERR_OK;}
void nat(bool on){
    for(int i=0;i<extra;i++)if(used(i)&&netif_is_up(&list[i].nic))ip_napt_enable_netif(&list[i].nic,on);
}
// Caller holds the TCP/IP lock.
void routes(bool on){
    for(int i=0;i<extra;i++)if(used(i)){
        auto& a=list[i];auto* n=&a.nic;
        if(on){
            a.txCount=a.rxCount=a.loss=0;
            ip4_addr_t ip,subnet,gw{};
            IP4_ADDR(&ip,192,168,i+6,254);IP4_ADDR(&subnet,255,255,255,0);
            memset(n,0,sizeof(*n));
            if(netif_add(n,&ip,&subnet,&gw,(void*)uintptr_t(i+1),init,tcpip_input)){
                netif_set_up(n);netif_set_link_up(n);
                if(shared)ip_napt_enable_netif(n,1);
            }
        }else{
            if(netif_is_up(n)){
                if(n->napt)ip_napt_enable_netif(n,0);
                netif_set_down(n);netif_remove(n);
            }
            if(a.tx){free(a.tx);a.tx=nullptr;}
            Datagram* d;while(xQueueReceive(a.ip,&d,0))free(d);
            a.lease=0;a.rx.reset();
        }
    }
}
void accept(int i,const Event& e){
    auto& a=list[i];
    if(!tunnelActive||!a.active()||!netif_is_up(&a.nic))return;
    auto& f=a.rx;auto& h=e.h;
    auto status=f.add(h.id,h.seq,h.count,e.tag,e.length,millis());
    if(status==IpFragments::More)return;
    if(status!=IpFragments::Complete||!fromLan(f.bytes+12,i+6)||fromField(f.bytes+16)||
        (!shared&&!fromLan(f.bytes+16,5))){a.loss++;ipDrops++;return;}
    pbuf* p=pbuf_alloc(PBUF_LINK,f.size,PBUF_RAM);
    if(!p||pbuf_take(p,f.bytes,f.size)!=ERR_OK||tcpip_input(p,&a.nic)!=ERR_OK){
        if(p)pbuf_free(p);
        a.loss++;ipDrops++;return;
    }
    a.rxCount++;ipRx++;
}
#include "fleet_ip.h"
#include "fanout.h"
void distribute(const uint8_t* data,unsigned n,bool sim,uint32_t number,bool group){
    // Use one monotonic frame number across both delivery modes. A change
    // never resets a rover's duplicate filter or replays an older queue.
    for(int i=0;i<extra;i++)if(used(i)){
        auto& a=list[i];a.serial=number-(group?0:1);
        if(group&&a.depth){a.expired+=a.depth;a.depth=a.head=0;}
    }
    if(!group)correctionsIn(data,n,sim);
}
void receive(const Event& e){
    if(!master||updating()||switching||!encrypted||!e.slot)return;
    int i=e.slot-1;
    auto& a=list[i];const auto& h=e.h;
    if(h.kind==PONG&&h.id==bootId&&h.seq==a.ping&&a.sentAt&&micros()-a.sentAt<450000){
        if(e.length==sizeof(RoverStatus)){RoverStatus r;memcpy(&r,e.tag,sizeof(r));a.revision=r.revision;}
        a.last=millis();if(wifi)rateTrial.confirmed(e.slot,a.last);a.signal=e.signal;a.downlink=h.rssi;
        publishRoute();
        LinkInfo info{0,RELEASE_ID,0,uint8_t(correctionsEnabled()|(routeFlags.load()<<1)|reportRate())};
        sendFrame(frame(CONFIRM,bootId,a.ping,micros()-a.sentAt,e.signal),sizeof(info),&info,e.slot);
        a.sentAt=0;
    }else if(h.kind==RT_INFO&&h.count==bootId&&h.id&&e.length>=sizeof(corrections::Stats)){
        corrections::Stats stats;memcpy(&stats,e.tag,sizeof(stats));
        if(stats.config.valid()){
            if(h.id!=a.boot){
                a.depth=a.lease=0;a.rx.reset();a.announce=0;
                if(a.tx){free(a.tx);a.tx=nullptr;}
                Datagram* old;while(xQueueReceive(a.ip,&old,0))free(old);
            }
            a.stats=stats;a.reported=millis();a.boot=h.id;
        }
    }else if(h.kind==RT_ACK&&h.id==bootId&&h.seq>a.ack&&h.seq<=a.serial){
        a.acks++;a.ack=h.seq;
    }else if(h.kind==IP_REQUEST&&h.count==bootId&&h.id==a.boot&&h.seq<=1){
        if(!h.seq)a.lease=0;
        else if(!a.fresh()||pausedRoute||(!savedRoute&&!tunnelActive)||!enableTunnel(uplink&&WiFi.status()==WL_CONNECTED)||!netif_is_up(&a.nic))return;
        else a.lease=millis();
        uint32_t dns=shared?uint32_t(WiFi.dnsIP(0)):0;
        if(shared&&!dns)dns=uint32_t(WiFi.gatewayIP());
        sendFrame(frame(IP_READY,h.id,h.seq,shared?1:0),shared?4:0,&dns,e.slot);
    }else if(h.kind==RP_IP_FRAGMENT)accept(i,e);
}
void maintain(){
    static uint32_t pingAt[extra]{},primaryAt=0;
    if(!mask||!encrypted||updating()||trial||switching||broadScan()||runUntil||setupAP)return;
    if(tunnelActive&&savedRoute&&!pausedRoute&&due(primaryAt)&&lastOk&&millis()-lastOk<5000&&!corrections::other.tunnel){
        sendFrame(frame(IP_WANT,bootId,1));primaryAt=millis()+2600;
    }
    for(int i=0;i<extra;i++)if(used(i)){
        auto& a=list[i];
        if(due(pingAt[i])){
            pingAt[i]=millis()+intervalMs;a.sentAt=micros();
            sendFrame(frame(PING,bootId,++a.ping,intervalMs),0,nullptr,i+1);
        }
        if(!a.fresh())continue;
        if(due(a.announce)){
            a.announce=millis()+1000;
            auto data=corrections::local;
            data.tunnel=tunnelActive;data.rssi=a.signal;
            sendFrame(frame(RT_INFO,bootId,corrections::ports()),sizeof(data),&data,i+1);
        }
        if(requestTunnel&&wantTunnel)continue;
        bool want=!pausedRoute&&(savedRoute||tunnelActive)&&!requestTunnel;
        if(due(a.ask)&&(bool(a.stats.tunnel)!=want||(want&&!a.active()))){
            sendFrame(frame(IP_WANT,bootId,want),0,nullptr,i+1);
            a.ask=millis()+1400;
        }
    }
}
#include "wifi_link.h"
#include "fleet_api.h"
}
