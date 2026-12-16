// Routed IPv4 adapter. The TCP/IP task only queues datagrams. The Arduino
// task serialises radio sends with other ESP-NOW traffic.
struct Datagram {uint16_t size;uint8_t bytes[1500];};
struct netif air{};
#if RANGE_N16R8
namespace fleet {
netif* interfaceFor(uint8_t net);

}
#endif
QueueHandle_t ipQueue=nullptr;
#include "ip_fragments.h"
IpFragments assembling{};
Datagram *outgoing=nullptr;
uint32_t ipSequence=0,nextLease=0,leaseExpiry=0;
uint16_t cursorIP=0;
uint8_t failedIP=0;
bool wantTunnel=false,requestTunnel=false;
volatile bool shared=false;
uint32_t requestLimit=0;
bool apMaster=false;
std::atomic<unsigned> ipRx=0,ipTx=0,ipDrops=0;
static constexpr uint16_t SLICE=208;
WiFiServer echoService(5090);
WiFiClient echoClient;
WiFiUDP echoUDP;
bool uplink=false;
IPAddress masterIP(192,168,5,1);
bool fromLan(const uint8_t* p,uint8_t subnet){return p[0]==192&&p[1]==168&&p[2]==subnet&&p[3]&&p[3]!=255;}
err_t queueDatagram(netif*,pbuf* p,const ip4_addr_t*){
    if(!tunnelActive||!encrypted||!ipQueue||p->tot_len<20||p->tot_len>1500)return ERR_RTE;
    // Keep the larger burst queue out of the internal TLS heap. Under
    // pressure drop the packet instead of consuming the internal reserve.
    Datagram *d=(Datagram*)(buffers::expanded?ps_malloc(sizeof(Datagram)):malloc(sizeof(Datagram)));
    if(!d){ipDrops++;return ERR_MEM;}
    d->size=p->tot_len;
    // Reserve four queue entries on PSRAM boards for the board itself.
    // Browsing on the USB host must not starve the management connection.
    if(pbuf_copy_partial(p,d->bytes,d->size,0)!=d->size||
       (buffers::expanded&&d->bytes[master?19:15]!=1&&uxQueueSpacesAvailable(ipQueue)<=4)||
       (master&&!fromLan(d->bytes+16,4))||(!master&&!fromLan(d->bytes+12,roverNet))||
       (!shared&&!fromLan(d->bytes+(master?12:16),5))||!xQueueSend(ipQueue,&d,0)){
        free(d);ipDrops++;return ERR_RTE;
    }
    return ERR_OK;
}
err_t airInit(netif* n){
    n->name[0]='r';n->name[1]='p';n->output=queueDatagram;
    n->mtu=1500;n->flags=NETIF_FLAG_LINK_UP;return ERR_OK;
}
netif* oldDefault=nullptr;
void disableTunnel(){
    if(!tunnelActive)return;
    tunnelActive=false;
#if RANGE_N16R8
    management::airAccess=false;
#endif
    UsbLan::setResolver(0);
    LOCK_TCPIP_CORE();
    if(netif_default==&air)netif_set_default(oldDefault);
    if(master&&shared){portRules(false);ip_napt_enable_netif(&air,0);}
#if RANGE_N16R8
    if(master)fleet::routes(false);
#endif
    netif_set_down(&air);netif_remove(&air);
    UNLOCK_TCPIP_CORE();
    echoClient.stop();echoService.end();echoUDP.stop();
    if(master
#if RANGE_N16R8
       &&!fleet::wifi
#endif
    ){
        if(apMaster){WiFi.enableAP(false);apMaster=false;}
        if(!uplink)esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
        esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
        configure(mode,powerIdx);
    }
    shared=false;
    if(outgoing){free(outgoing);outgoing=nullptr;}
    Datagram *d;while(xQueueReceive(ipQueue,&d,0))free(d);
    assembling.reset();
    logLineUSB("TUNNEL off");message("IP tunnel stopped");
}
bool enableTunnel(bool routeInternet){
    if(setupAP||!encrypted||updating()||(!master&&!hotspot&&!usbLan))return false;
    if(tunnelActive){
        // Reapply NAT and the rover default route after a Wi-Fi interruption
        // without disrupting the two local subnets or the correction channel.
        if(shared!=routeInternet){
            LOCK_TCPIP_CORE();
            if(master){if(!routeInternet)portRules(false);ip_napt_enable_netif(&air,routeInternet?1:0);}
            else netif_set_default(routeInternet?&air:oldDefault);
#if RANGE_N16R8
            if(master)fleet::nat(routeInternet);
#endif
            shared=routeInternet;
            UNLOCK_TCPIP_CORE();
        }
        return true;
    }
    if(!ipQueue)ipQueue=xQueueCreate(buffers::ipSlots()+(buffers::expanded?4:0),sizeof(Datagram*));
    if(!ipQueue)return false;
    if(master&&!usbLan&&!apMaster){
        if(!WiFi.enableAP(true)||!WiFi.softAPConfig(masterIP,masterIP,IPAddress(255,255,255,0))||
           !WiFi.softAP("RangePair-Base",accessConfig.wifi,CHANNEL,0,2,false,WIFI_AUTH_WPA2_PSK)){
            WiFi.enableAP(false);return false;
        }
        apMaster=true;
        esp_wifi_set_protocol(WIFI_IF_AP,BGN);
        esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
        if(!uplink)esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
        WiFi.setSleep(false);configure(mode,powerIdx);
    }
    ip4_addr_t ip,mask,gw;
    IP4_ADDR(&ip,192,168,(master?4:5),254);
    IP4_ADDR(&mask,255,255,255,0);ip4_addr_set_zero(&gw);
    memset(&air,0,sizeof(air));
    LOCK_TCPIP_CORE();
    oldDefault=netif_default;
    bool ok=netif_add(&air,&ip,&mask,&gw,nullptr,airInit,tcpip_input)!=nullptr;
    if(ok){netif_set_up(&air);netif_set_link_up(&air);}
    UNLOCK_TCPIP_CORE();
    if(!ok){
#if RANGE_N16R8
        if(fleet::wifi)return false; // The AP still carries corrections.
#endif
        if(apMaster){WiFi.enableAP(false);apMaster=false;}return false;
    }
    shared=routeInternet;tunnelActive=true;
    LOCK_TCPIP_CORE();
    if(shared&&!master)netif_set_default(&air);
    if(shared&&master)ip_napt_enable_netif(&air,1);
#if RANGE_N16R8
    if(master)fleet::routes(true);
#endif
    UNLOCK_TCPIP_CORE();
    echoService.begin();echoService.setNoDelay(true);
    if(!echoUDP.begin(master?masterIP:IPAddress(192,168,roverNet,1),5090))logLineUSB("ERROR UDP echo bind");
    ipRx=ipTx=ipDrops=0;leaseExpiry=millis()+15000;
    logLineUSB("TUNNEL active");message("Encrypted IPv4 tunnel active");
    return true;
}
void acceptIP(const Event &e){
    if(!encrypted||!tunnelActive)return;
    const auto& h=e.h;
    auto result=assembling.add(h.id,h.seq,h.count,e.tag,e.length,millis());
    if(result==IpFragments::Invalid){ipDrops++;return;}
    if(result!=IpFragments::Complete)return;
    uint8_t* b=assembling.bytes;
#if RANGE_N16R8
    if(master&&fleet::mask&&b[16]==192&&b[17]==168&&b[18]>=6&&b[18]<=8){ipDrops++;return;}
#endif
    if((master&&!fromLan(b+12,4))||(!master&&!fromLan(b+16,roverNet))||
       (!shared&&!fromLan(b+(master?16:12),5))){ipDrops++;return;}
    // A packet going to an associated Wi-Fi client still needs room for
    // the Ethernet header added by etharp_output after IP forwarding.
    pbuf* p=pbuf_alloc(PBUF_LINK,assembling.size,PBUF_RAM);
    if(!p){ipDrops++;return;}
    if(pbuf_take(p,b,assembling.size)!=ERR_OK||tcpip_input(p,&air)!=ERR_OK){pbuf_free(p);ipDrops++;}
    else ipRx++;
}
void sendIP(){
    if(!outgoing){
        if(!xQueueReceive(ipQueue,&outgoing,0))return;
        ipSequence++;cursorIP=0;failedIP=0;
    }
    unsigned len=std::min(unsigned(SLICE),unsigned(outgoing->size-cursorIP));
    if(sendFrame(frame(RP_IP_FRAGMENT,ipSequence,cursorIP,outgoing->size),len,outgoing->bytes+cursorIP)){
        cursorIP+=len;failedIP=0;
        if(cursorIP<outgoing->size)return;
        ipTx++;
    }else if(++failedIP<3)return;
    else ipDrops++;
    free(outgoing);outgoing=nullptr;
}
// Echo targets allow the phone to measure TCP or UDP through the routed link.
// lwIP rejects a UDP socket bound to the AP when the egress adapter has
// another address. Explicitly choose both interfaces for local echo traffic.
// The receiving socket retains its port. This PCB is only used for output.
bool sendEchoDatagram(uint16_t from,uint32_t target,uint16_t port,const uint8_t *bytes,uint16_t count){
    if(!from||!port||!count||count>640)return false;
    err_t result=ERR_RTE;
    LOCK_TCPIP_CORE();
    if(tunnelActive&&netif_is_up(&air)){
        ip_addr_t src{},dst{};
        IP_ADDR4(&src,192,168,(master?5:roverNet),1);
        ip_addr_set_ip4_u32(&dst,target);
        udp_pcb* pcb=udp_new_ip_type(IPADDR_TYPE_V4);
        pbuf* p=pbuf_alloc(PBUF_TRANSPORT,count,PBUF_RAM);
        if(p&&pcb&&pbuf_take(p,bytes,count)==ERR_OK){
            pcb->local_port=from;
            netif* via=&air;
#if RANGE_N16R8
            if(master)via=fleet::interfaceFor((ntohl(target)>>8)&255);
#endif
            if(via)result=udp_sendto_if_src(pcb,p,&dst,port,via,&src);
        }else result=ERR_MEM;
        if(p)pbuf_free(p);
        if(pcb)udp_remove(pcb);
    }
    UNLOCK_TCPIP_CORE();
    return result==ERR_OK;
}
bool echoAllowed(IPAddress addr){
#if RANGE_N16R8
    if(master)return fieldNet(ntohl(uint32_t(addr))>>8);
#endif
    return addr[0]==192&&addr[1]==168&&addr[2]==(master?4:5);
}
void echoTick(){
    if(!echoClient||!echoClient.connected()){
        echoClient=echoService.accept();
        if(echoClient){
            IPAddress addr=echoClient.remoteIP();
            if(!echoAllowed(addr))echoClient.stop();
            else echoClient.setNoDelay(true);
        }
    }
    uint8_t data[640];
    if(echoClient&&echoClient.available()){
        int n=echoClient.read(data,sizeof(data));
        // Keep a stalled benchmark client from holding up RTCM and pings.
        if(n>0&&send(echoClient.fd(),data,n,MSG_DONTWAIT)!=n){
            echoClient.stop();ipDrops++;
        }
    }
    if(echoUDP.parsePacket()){
        auto addr=echoUDP.remoteIP();auto port=echoUDP.remotePort();
        int n=echoUDP.read(data,sizeof(data));
        if(n>0&&echoAllowed(addr)){
            if(!sendEchoDatagram(5090,uint32_t(addr),port,data,n))ipDrops++;
        }
    }
}
bool routeStarting(){return tunnelActive||(requestTunnel&&wantTunnel);}
void setTunnelRequest(bool enabled){
    if(!master&&!fieldPolicy::allowRoute(enabled,book->running)){
        message("Finish the rover walk before starting the tunnel.");return;
    }
    if((enabled&&stationBusy())||!encrypted||updating()||runUntil||switching||alternate||trial||(!master&&!hotspot&&!usbLan)){
        if(!enabled)disableTunnel();
        else message("Tunnel needs encryption, rover LAN and idle link");
        return;
    }
    wantTunnel=enabled;requestTunnel=true;nextLease=millis();requestLimit=millis()+13000;
    if(!enabled)disableTunnel();
    message(enabled?"Starting encrypted tunnel":"Stopping tunnel");
}
#if RANGE_N16R8
// Base owns the preference. A lost lease never changes NVS. A pause ends on
// reboot, after a benchmark/update, or on its deadline if no task was started.
bool savedRoute=false,pausedRoute=false,resumeSession=false;
uint32_t pauseUntil=0,autoAt=0,routeRetry=0,routeTimeout=0;
unsigned askRoute=0;
bool routeChanging(){return requestTunnel||askRoute;}
void publishRoute(){
    routeFlags=16u|(savedRoute?1u:0u)|(pausedRoute?2u:0u)|
        (management::localBase&&server?4u:0u)|(management::homeIP&&server?8u:0u);
}
void routeAfterTask(){
    if(master&&pausedRoute){
        pausedRoute=false;autoAt=millis()+2500;publishRoute();
    }
}
void routeCommand(unsigned action){
    if(action>5||setupAP||updating()||switching||trial||alternate||runUntil||pendingBoot()){
        message("Tunnel busy. Wait and retry.");return;
    }
    if(!master){
        if(action<=1){setTunnelRequest(action);return;}
        if(!encrypted||!lastOk||millis()-lastOk>5000||!(routeFlags.load()&16)){
            message("Connect the updated base first.");return;
        }
        askRoute=action;routeRetry=millis();routeTimeout=millis()+12000;
        message("Requesting tunnel setting from base");return;
    }
    bool start=action&1;
    if(start&&(!encrypted||(book&&book->running)||roverStatus.walking)){
        message("Enable encryption and finish walks first.");return;
    }
    if(action==2||action==3){
        if(savedRoute!=start&&prefs.putBool("routeAuto",start)!=1){
            message("Tunnel preference could not be saved");return;
        }
        savedRoute=start;
    }
    // Pausing a session-only route must not change its boot preference.
    resumeSession=action==4&&!savedRoute&&(tunnelActive||resumeSession);
    pausedRoute=!start&&(savedRoute||resumeSession);
    pauseUntil=millis()+300000;
    autoAt=millis()+3500;publishRoute();
    setTunnelRequest(start);
}
void routeTick(){
    if(!master){
        if(!askRoute)return;
        unsigned mode=routeFlags.load()&3;
        bool done=askRoute==2?!mode&&!tunnelActive:askRoute==3?mode==1&&tunnelActive:
            askRoute==4?!tunnelActive&&(mode==0||(mode&2)):tunnelActive&&!(mode&2);
        if(done||due(routeTimeout)){
            askRoute=0;message(done?"Tunnel setting confirmed":"Tunnel change unconfirmed");return;
        }
        if(!requestTunnel&&lastId&&due(routeRetry)){
            sendFrame(frame(IP_REQUEST,bootId,askRoute,lastId));routeRetry=millis()+1600;
        }
        return;
    }
    // The rover reports its walk in every pong. Hold routing even after
    // the browser goes away or a long walk exceeds the normal pause.
    static bool wasWalking=false;
    bool walking=(book&&book->running)||roverStatus.walking;
    if(!walking&&pausedRoute&&(wasWalking||due(pauseUntil)))routeAfterTask();
    wasWalking=walking;
    if(tunnelActive&&!pausedRoute)resumeSession=false;
    if((!savedRoute&&!resumeSession)||pausedRoute||tunnelActive||requestTunnel||pendingBoot()||
       stationBusy()||setupAP||switching||trial||alternate||runUntil||!due(autoAt)||
       (book&&book->running)||roverStatus.walking||!lastOk||millis()-lastOk>4500)return;
    autoAt=millis()+5000;
    setTunnelRequest(true);
}
#endif
void tunnelControl(const Header& h,uint32_t dns=0){
    if((stationBusy()&&!tunnelActive&&!(master&&h.kind==IP_REQUEST&&!h.seq))||!encrypted||updating()||switching||trial||alternate||runUntil)return;
    if(master&&h.kind==IP_REQUEST&&h.count==bootId){
#if RANGE_N16R8
        if(h.seq>=2){if(h.seq<=5)routeCommand(h.seq);return;}
        // Ignore stale renewal packets while waiting for the stop acknowledgement.
        if(h.seq==1&&requestTunnel&&!wantTunnel)return;
        if(!h.seq){
            autoAt=millis()+10000;
            if(savedRoute&&!requestTunnel&&!pausedRoute){
                pausedRoute=true;pauseUntil=millis()+300000;publishRoute();
            }
        }else if(pausedRoute){pausedRoute=false;publishRoute();}
#endif
        if(h.seq==0){
#if RANGE_N16R8
            if(!fleet::hasLease()||pausedRoute||!savedRoute)
#endif
            disableTunnel();
            wantTunnel=requestTunnel=false;
        }
        else if(h.seq==1&&!enableTunnel(uplink&&WiFi.status()==WL_CONNECTED))return;
        leaseExpiry=millis()+15000;
        if(shared){
            dns=uint32_t(WiFi.dnsIP(0));
            if(!dns)dns=uint32_t(WiFi.gatewayIP());
        }
        sendFrame(frame(IP_READY,h.id,h.seq,shared?1:0),shared?sizeof(dns):0,&dns);
    }else if(!master&&h.kind==IP_READY&&h.id==bootId&&h.seq==unsigned(wantTunnel)){
        if(wantTunnel&&!enableTunnel(h.count==1))return;
        UsbLan::setResolver(wantTunnel&&shared?dns:0);
        requestTunnel=false;leaseExpiry=millis()+15000;
    }else if(!master&&h.kind==IP_WANT&&h.id==lastId){
        setTunnelRequest(h.seq==1);
    }
}
void tunnelTick(){
#if RANGE_N16R8
    static bool wasUpdating=false;
    if(updating())wasUpdating=true;
    else if(wasUpdating){wasUpdating=false;routeAfterTask();}
#endif
    if(!encrypted||updating())return;
#if RANGE_N16R8
    routeTick();
#endif
    if(requestTunnel&&due(requestLimit)){
        requestTunnel=wantTunnel=false;
#if RANGE_N16R8
        if(master&&savedRoute&&!pausedRoute&&fleet::hasLease()){
            message("Primary rover timed out. Other leases remain active.");return;
        }
#endif
        disableTunnel();message("IP tunnel request expired. Check both boards.");return;
    }
    if(!master&&(wantTunnel||requestTunnel)&&lastId&&due(nextLease)){
        sendFrame(frame(IP_REQUEST,bootId,wantTunnel,lastId));nextLease=millis()+(requestTunnel?750:3000);
    }
    if(master&&requestTunnel&&due(nextLease)){
        sendFrame(frame(IP_WANT,bootId,wantTunnel));nextLease=millis()+900;
        if(tunnelActive&&wantTunnel)requestTunnel=false;
    }
    if(!tunnelActive)return;
    if(due(leaseExpiry)
#if RANGE_N16R8
       &&!(master&&fleet::hasLease())
#endif
    ){
        disableTunnel();wantTunnel=requestTunnel=false;return;
    }
    if(master&&shared!=uplink)enableTunnel(uplink);
    if(master&&shared)portRules(true);
    echoTick();
    if(ipAllowed()){
#if RANGE_N16R8
        if(master&&fleet::mask){fleet::sendNext();return;}
#endif
        sendIP();
    }
}
