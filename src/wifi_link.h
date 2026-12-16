// Timed range comparison. ESP-NOW coordinates the cutover only. During
// the test every frame, including pings, IP and RTCM, uses ordinary UDP.
struct Invitation {uint8_t random[16],slot;uint16_t seconds;};
Invitation ticket{};
int radioFd=-1;
uint32_t until=0,sentSeq=0,receivedSeq[extra+1]{},samples=0;
uint32_t session=0;
const uint16_t linkPort=43051;
const char* reason="Ready";
uint32_t linkAddr(int slot){return uint32_t(IPAddress(192,168,253,slot+1));}
int rssiFor(int slot){
    if(!master)return WiFi.RSSI();
    wifi_sta_list_t sta{};
    const auto* dest=slot?members[slot-1].mac:ROVER;
    if(esp_wifi_ap_get_sta_list(&sta)==ESP_OK)
        for(int i=0;i<sta.num;i++)if(!memcmp(dest,sta.sta[i].mac,6))return sta.sta[i].rssi;
    return 0;
}
struct Wire {uint8_t nonce[16];uint32_t sequence;uint8_t sender;uint8_t payload[250+16];};
constexpr unsigned prefix=offsetof(Wire,payload);
bool macFor(int slot,const Wire& w,unsigned n,uint8_t* hash){
    const auto* key=slot?members[slot-1].auth:authKey;
    return !mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),key,32,(const uint8_t*)&w,prefix+n,hash);
}
bool datagram(int slot,const uint8_t* data,unsigned n){
    if(n>250||radioFd<0||(!master&&WiFi.status()!=WL_CONNECTED))return false;
    Wire w{};w.sequence=++sentSeq;w.sender=master?0:ticket.slot+1;
    memcpy(w.nonce,ticket.random,16);memcpy(w.payload,data,n);
    uint8_t hash[32];if(!macFor(slot,w,n,hash))return false;
    memcpy(w.payload+n,hash,16);
    sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(linkPort);
    dest.sin_addr.s_addr=linkAddr(master?slot+1:0);
    bool ok=sendto(radioFd,&w,prefix+n+16,MSG_DONTWAIT,(sockaddr*)&dest,sizeof(dest))==int(prefix+n+16);
    if(ok)radioDelivered+=n;
    lastRate=-1;return ok;
}
void pump(){
    if(radioFd<0)return;
    for(int k=0;k<6;k++){
        sockaddr_in src{};socklen_t size=sizeof(src);
        Wire w{};
        int len=recvfrom(radioFd,&w,sizeof(w),MSG_DONTWAIT,(sockaddr*)&src,&size);
        if(len<0)return;
        int n=len-int(prefix)-16;
        if(n<20||n>250||src.sin_port!=htons(linkPort)||w.sender>extra+1||
            (master?!w.sender:bool(w.sender))||src.sin_addr.s_addr!=linkAddr(w.sender)||
            memcmp(ticket.random,w.nonce,16))continue;
        int slot=master?w.sender-1:0;
        if(slot&&!used(slot-1))continue;
        uint8_t hash[32];
        if(!macFor(slot,w,n,hash)||mbedtls_ct_memcmp(hash,w.payload+n,16)||w.sequence<=receivedSeq[slot])continue;
        receivedSeq[slot]=w.sequence;
        Event e{};e.slot=slot;memcpy(&e.h,w.payload,sizeof(Header));
        if(e.h.magic!=linkMagic()||!valid(e.h.mode,e.h.power))continue;
        e.signal=(e.h.kind==PING||e.h.kind==PONG||e.h.kind==RT_INFO)?rssiFor(slot):0;
        e.length=n-sizeof(Header);memcpy(e.tag,w.payload+sizeof(Header),e.length);
        if(xQueueSend(inbox,&e,0)){radioReceived+=n;samples++;}
    }
}
void stopWifi(){
    if(!wifi)return;
    if(master){
        for(int k=0;k<3;k++){
            sendFrame(frame(WLAN_END,bootId,session));
            for(int i=0;i<extra;i++)if(used(i))sendFrame(frame(WLAN_END,bootId,session),0,nullptr,i+1);
            delay(12);
        }
    }
    if(radioFd>=0)close(radioFd);
    radioFd=-1;
    if(master)WiFi.enableAP(false);
    else{WiFi.setAutoReconnect(false);WiFi.disconnect(false,true);WiFi.config(INADDR_NONE,INADDR_NONE,INADDR_NONE);}
    memset(&ticket,0,sizeof(ticket));
    esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
    if(!master||!uplink)esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
    configure(mode,powerIdx);WiFi.setSleep(false);wifi=false;nextPing=millis()+180;
    reason="ESP-NOW restored";logLineUSB(reason);
}
bool startWifi(){
    char name[32],pass[33];
    snprintf(name,sizeof(name),"RangePair-Link-%02X%02X",MASTER[4],MASTER[5]);
    for(int i=0;i<16;i++)snprintf(pass+i*2,3,"%02x",ticket.random[i]);
    // Derive a public session ID instead of putting the WPA2 key in UDP.
    uint8_t hash[32];
    if(mbedtls_sha256(ticket.random,sizeof(ticket.random),hash,0))return false;
    memcpy(ticket.random,hash,16);
    wifi=true;sentSeq=samples=0;memset(receivedSeq,0,sizeof(receivedSeq));
    until=millis()+uint32_t(ticket.seconds)*1000;
    IPAddress ap(192,168,253,1),ip(192,168,253,ticket.slot+2),subnet(255,255,255,0);
    bool ok;
    if(master){
        ok=WiFi.enableAP(true)&&WiFi.softAPConfig(ap,ap,subnet)&&WiFi.softAP(name,pass,CHANNEL,0,extra+1,false,WIFI_AUTH_WPA2_PSK);
        if(ok)ok=esp_wifi_set_protocol(WIFI_IF_AP,BGN)==ESP_OK;
    }else{
        WiFi.setAutoReconnect(true);
        ok=esp_wifi_set_protocol(WIFI_IF_STA,BGN)==ESP_OK&&WiFi.config(ip,ap,subnet);
        if(ok)WiFi.begin(name,pass,CHANNEL);
    }
    if(ok){
        radioFd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        sockaddr_in local{};local.sin_family=AF_INET;local.sin_port=htons(linkPort);
        local.sin_addr.s_addr=master?uint32_t(ap):INADDR_ANY;
        ok=radioFd>=0&&bind(radioFd,(sockaddr*)&local,sizeof(local))==0;
    }
    if(!ok){stopWifi();reason="Wi-Fi setup failed";return false;}
    WiFi.setSleep(false);esp_wifi_set_max_tx_power(powers[powerIdx].dbm*4);
    nextPing=millis()+700;
    reason="Comparing direct Wi-Fi";logLineUSB(reason);return true;
}
bool compare(unsigned seconds){
    if(!master||!usbLan||!encrypted||wifi||stationBusy()||trial||switching||runUntil||
        !corrections::linked()||!lastOk||millis()-lastOk>4500||roverStatus.revision<629||pendingBoot()||updating()||
        seconds<30||seconds>7200)return false;
    esp_fill_random(ticket.random,16);ticket.seconds=seconds;session=esp_random()|1;
    if(!sendFrame(frame(WLAN_JOIN,bootId,session,corrections::remoteBoot),sizeof(ticket),&ticket))return false;
    for(int i=0;i<extra;i++)if(used(i)&&list[i].fresh()){
        ticket.slot=i+1;
        sendFrame(frame(WLAN_JOIN,bootId,session,list[i].boot),sizeof(ticket),&ticket,i+1);
    }
    ticket.slot=0;return startWifi();
}
void join(const Event& e){
    auto& h=e.h;
    if(master||!encrypted||h.id!=lastId||updating()||switching)return;
    if(h.kind==WLAN_END&&wifi&&session==h.seq){stopWifi();return;}
    if(h.kind!=WLAN_JOIN||wifi||!h.seq||h.seq==session||h.count!=bootId||e.length!=sizeof(ticket))return;
    Invitation proposed;memcpy(&proposed,e.tag,sizeof(ticket));
    if(proposed.seconds<30||proposed.seconds>7200||proposed.slot!=(roverNet==4?0:roverNet-5))return;
    ticket=proposed;session=h.seq;startWifi();
}
