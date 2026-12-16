// Ordinary AP + station mode. No ESP-NOW packets are needed once joined.
// The same application services run over authenticated UDP on a private WLAN.
#include "wifi_session.h"
struct Invitation {
    uint32_t id;
    uint16_t seconds; // zero means persistent
    uint8_t slot,network;
    char password[64];
};
Invitation ticket{};
int radioFd=-1;
uint32_t reconnectAt=0,until=0,sentSeq=0,samples=0,controlAt=0,joinDeadline=0;
uint64_t txId=0;
WifiTransition transition;
std::atomic<bool> durable{false};
bool savedWifi(){return durable.load();}
const uint16_t linkPort=43051;
const char* reason="Ready";
struct Session {
    WifiWindow window;
    uint64_t reply=0,candidate=0;
    uint32_t askAt=0,seen=0;
};
Session sessions[extra+1]{};
uint64_t rand64(){uint64_t out;esp_fill_random(&out,sizeof(out));return out|1;}
unsigned own(){return master?0:ticket.slot+1;}
uint32_t linkAddr(int slot){
    return uint32_t(IPAddress(192,168,ticket.network,slot?(ticket.network==5?239:1)+slot:1));
}
int rssiFor(int slot){
    if(!master)return WiFi.RSSI();
    wifi_sta_list_t sta{};
    const auto* dest=slot?members[slot-1].mac:ROVER;
    if(esp_wifi_ap_get_sta_list(&sta)==ESP_OK)
        for(int i=0;i<sta.num;i++)if(!memcmp(dest,sta.sta[i].mac,6))return sta.sta[i].rssi;
    return 0;
}
struct Wire {
    uint64_t senderId,challenge;
    uint32_t sequence;
    uint8_t sender,type;
    uint8_t payload[250+16];
};
constexpr unsigned prefix=offsetof(Wire,payload);
#include "wifi_reader.h"
bool cryptogram(int slot,Wire& w,uint8_t* plain,unsigned len,bool seal){
    // Direction, roster and connection are part of the key derivation.
    // Encrypt application traffic even when local users share the access point.
    const uint8_t* secret=slot?members[slot-1].auth:authKey;
    uint8_t context[32]={'R','P','W',1,w.sender,uint8_t(master?slot:ticket.slot)};
    memcpy(context+8,&ticket.id,4);memcpy(context+12,&w.senderId,8);
    memcpy(context+20,&w.challenge,8);
    uint8_t key[32];
    auto* hash=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if(mbedtls_md_hmac(hash,secret,32,context,sizeof(context),key))return false;
    if(w.type){
        uint8_t tag[32];
        if(len||mbedtls_md_hmac(hash,key,32,(uint8_t*)&w,prefix,tag))return false;
        if(!seal)return !mbedtls_ct_memcmp(w.payload,tag,16);
        memcpy(w.payload,tag,16);return true;
    }
    uint32_t nonce[3]={0,0,w.sequence};
    mbedtls_gcm_context ctx;mbedtls_gcm_init(&ctx);
    int rc=mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256);
    if(!rc){
        if(seal)rc=mbedtls_gcm_crypt_and_tag(&ctx,MBEDTLS_GCM_ENCRYPT,len,(uint8_t*)nonce,sizeof(nonce),
            (uint8_t*)&w,prefix,plain,w.payload,16,w.payload+len);
        else rc=mbedtls_gcm_auth_decrypt(&ctx,len,(uint8_t*)nonce,sizeof(nonce),
            (uint8_t*)&w,prefix,w.payload+len,16,w.payload,plain);
    }
    mbedtls_gcm_free(&ctx);return !rc;
}
bool emit(int slot,const uint8_t* data,unsigned n,unsigned type,uint64_t challenge){
    if(n>250||radioFd<0||(!master&&WiFi.status()!=WL_CONNECTED))return false;
    Wire w{};w.type=type;w.sender=own();w.senderId=txId;w.challenge=challenge;
    if(!type){
        if(!challenge||sentSeq==UINT32_MAX)return false;
        w.sequence=++sentSeq;
    }
    if(!cryptogram(slot,w,const_cast<uint8_t*>(data),n,true))return false;
    sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(linkPort);
    dest.sin_addr.s_addr=linkAddr(master?slot+1:0);
    bool ok=sendto(radioFd,&w,prefix+n+16,MSG_DONTWAIT,(sockaddr*)&dest,sizeof(dest))==int(prefix+n+16);
    if(ok&&!type)radioDelivered+=n;
    if(!ok)reader::sendErrors++;
    lastRate=-1;return ok;
}
bool datagram(int slot,const uint8_t* data,unsigned n){
    bool ok=emit(slot,data,n,0,sessions[slot].reply);
    if(!ok)reader::failed++;
    return ok;
}
void pump(TickType_t wait){
    if(!reader::active||uxQueueMessagesWaiting(inbox))return;
    for(int k=0;k<8;k++){
        reader::Item item;
        if(!xQueueReceive(reader::queue,&item,k?0:wait))return;
        auto& src=item.src;
        auto& w=item.wire;
        int n=item.len-int(prefix)-16;
        if(n<0||n>250||src.sin_port!=htons(linkPort)||w.sender>extra+1||
            (master?!w.sender:bool(w.sender))||src.sin_addr.s_addr!=linkAddr(w.sender)||!w.senderId){reader::invalid++;continue;}
        int slot=master?w.sender-1:0;
        if(slot&&!used(slot-1))continue;
        auto& s=sessions[slot];uint8_t plain[250];
        if(!cryptogram(slot,w,plain,n,false)){reader::auth++;continue;}
        if(w.type==1){
            // A new authenticated sender must answer a fresh challenge, even
            // if a previously recorded hello is replayed after a restart.
            if(s.candidate!=w.senderId){
                s.candidate=w.senderId;s.window={};s.window.challenge=rand64();
                s.askAt=0;
            }
            emit(slot,nullptr,0,2,s.window.challenge);continue;
        }
        if(w.type==2){s.reply=w.challenge;continue;}
        if(w.type||n<20||s.candidate!=w.senderId||!s.window.accept(w.senderId,w.challenge,w.sequence)){reader::stale++;continue;}
        Event e{};e.slot=slot;memcpy(&e.h,plain,sizeof(Header));
        if(e.h.magic!=linkMagic()||!valid(e.h.mode,e.h.power)){reader::invalid++;continue;}
        e.signal=(e.h.kind==PING||e.h.kind==PONG||e.h.kind==RT_INFO)?rssiFor(slot):0;
        e.length=n-sizeof(Header);memcpy(e.tag,plain+sizeof(Header),e.length);
        s.seen=millis();
        if(xQueueSend(inbox,&e,0)){radioReceived+=n;samples++;}
        else reader::overflow++;
        return;
    }
}
bool persistLink(bool enable){
    if(enable){
        if(prefs.putBytes("wifiLink1",&ticket,sizeof(ticket))!=sizeof(ticket))return false;
    }else if(prefs.isKey("wifiLink1")&&!prefs.remove("wifiLink1"))return false;
    durable=enable;return true;
}
bool setApCeiling(unsigned rate,bool reconnect){
    if(!WifiRateTrial::valid(rate))return false;
    const uint8_t protocols=rate==11?WIFI_PROTOCOL_11B:
        rate==54?(WIFI_PROTOCOL_11B|WIFI_PROTOCOL_11G):BGN;
    uint8_t actual=0;
    if(esp_wifi_set_protocol(WIFI_IF_AP,protocols)!=ESP_OK||
       esp_wifi_get_protocol(WIFI_IF_AP,&actual)!=ESP_OK||actual!=protocols)return false;
    // Reassociate so stations renegotiate supported rates, including after rollback.
    if(reconnect&&esp_wifi_deauth_sta(0)!=ESP_OK)return false;
    wifiMax=rate;
    return true;
}
void undoRate(){
    rateTrial.reset(rateTrial.saved);
    if(!setApCeiling(rateTrial.saved,true)){
        reason="Rate restore failed. Restarting base.";lanRestart=millis()+1400;
    }else reason="Could not confirm all rovers or save. Previous maximum restored.";
    checkingRate=false;
    logfUSB("WIFIMAX %s\n",reason);status();
}
void changeRate(unsigned rate){
    if(!master||!WifiRateTrial::valid(rate)||probing||directProbe||stationBusy()||alternate||!buffers::expanded||lanRestart||transition.saving||
       (wifi&&!durable)){reason="Finish the link change or timed comparison first.";return;}
    if(!wifi){
        if(prefs.putUChar("wifiMax",rate)!=1){reason="Could not save maximum.";return;}
        rateTrial.reset(rate);wifiMax=rate;reason="Maximum saved for the next Wi-Fi link.";return;
    }
    if(!lastOk||millis()-lastOk>=4500||roverStatus.walking||(book&&book->running)){
        reason="Finish walks and connect the primary rover first.";return;
    }
    for(int i=0;i<extra;i++)if(used(i)&&!list[i].fresh()){
        reason="Connect all registered rovers first.";return;
    }
    if(!rateTrial.begin(rate,mask.load(),millis())){reason="Maximum unchanged.";return;}
    checkingRate=true;
    if(!setApCeiling(rate,true)){undoRate();return;}
    reason="Checking every rover. Previous maximum returns in 30 seconds if needed.";
}
void rateTick(){
    if(!master||!rateTrial.active())return;
    if(rateTrial.expired(millis())){undoRate();return;}
    if(!rateTrial.complete()||!lastOk||millis()-lastOk>=4500)return;
    for(int i=0;i<extra;i++)if(used(i)&&!list[i].fresh())return;
    if(prefs.putUChar("wifiMax",rateTrial.target)!=1){undoRate();return;}
    rateTrial.reset(rateTrial.target);checkingRate=false;
    reason="Wi-Fi maximum saved. All rovers replied.";
    logfUSB("WIFIMAX %s\n",reason);status();
}
void stopWifi(bool announce=true){
    if(!wifi)return;
    if(!persistLink(false)){reason="Storage error. Retry the change.";return;}
    if(master&&rateTrial.active()){rateTrial.reset(rateTrial.saved);checkingRate=false;wifiMax=rateTrial.saved;}
    if(master&&announce){
        for(int k=0;k<4;k++){
            sendFrame(frame(WLAN_END,bootId,ticket.id));
            for(int i=0;i<extra;i++)if(used(i))sendFrame(frame(WLAN_END,bootId,ticket.id),0,nullptr,i+1);
            delay(20);
        }
    }
    reader::stop();
    if(radioFd>=0)close(radioFd);
    radioFd=-1;
    if(master){
        esp_wifi_set_protocol(WIFI_IF_AP,BGN);
        if(!apMaster||!tunnelActive){WiFi.enableAP(false);apMaster=false;}
    }else{
        WiFi.setAutoReconnect(false);WiFi.disconnect(false,true);
        WiFi.config(INADDR_NONE,INADDR_NONE,INADDR_NONE);
    }
    ticket={};transition={};until=joinDeadline=0;
    esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
    if(!master||!uplink)esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
    wifi=false;configure(mode,powerIdx);WiFi.setSleep(false);nextPing=millis()+180;
    reason="ESP-NOW restored";logLineUSB(reason);
}
bool startWifi(){
    char name[32];
    if(ticket.network==5)strcpy(name,"RangePair-Base");
    else snprintf(name,sizeof(name),"RangePair-Link-%02X%02X",MASTER[4],MASTER[5]);
    wifi=true;sentSeq=samples=0;txId=rand64();
    for(auto& s:sessions)s={};
    until=ticket.seconds?millis()+uint32_t(ticket.seconds)*1000:0;
    IPAddress ap(linkAddr(0)),ip(linkAddr(own())),subnet(255,255,255,0);
    bool ok;
    if(master){
        ok=WiFi.enableAP(true)&&WiFi.softAPConfig(ap,ap,subnet)&&
           WiFi.softAP(name,ticket.password,CHANNEL,0,ticket.network==5?6:4,false,WIFI_AUTH_WPA2_PSK);
        if(ok)ok=setApCeiling(rateTrial.saved,false);
        if(ok&&ticket.network==5)apMaster=true;
    }else{
        WiFi.setAutoReconnect(true);
        ok=esp_wifi_set_protocol(WIFI_IF_STA,BGN)==ESP_OK&&WiFi.config(ip,ap,subnet);
        if(ok){reconnectAt=millis()+7500;WiFi.begin(name,ticket.password,0);}
    }
    if(ok){
        radioFd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        sockaddr_in local{};local.sin_family=AF_INET;local.sin_port=htons(linkPort);
        local.sin_addr.s_addr=master?uint32_t(ap):INADDR_ANY;
        ok=radioFd>=0&&bind(radioFd,(sockaddr*)&local,sizeof(local))==0;
    }
    if(ok)ok=reader::start();
    if(!ok){
        if(durable){reason="Wi-Fi unavailable. Retrying";lanRestart=millis()+5000;}
        else {stopWifi(false);reason="Wi-Fi setup failed";}
        return false;
    }
    WiFi.setSleep(false);esp_wifi_set_max_tx_power(powers[powerIdx].dbm*4);
    nextPing=millis()+700;controlAt=millis();
    reason=durable?"Direct Wi-Fi saved":ticket.seconds?"Timed Wi-Fi comparison":"Verifying each Wi-Fi link";
    logLineUSB(reason);return true;
}
void restoreWifi(){
    if(setupAP||!encrypted||prefs.getBytesLength("wifiLink1")!=sizeof(ticket))return;
    Invitation p{};
    if(prefs.getBytes("wifiLink1",&p,sizeof(p))!=sizeof(p)||!p.id||p.seconds||p.password[63]||
       strlen(p.password)<8||p.slot!=(roverNet==4?0:roverNet-5)||
       (p.network!=5&&p.network!=253)||(master&&p.network!=(usbLan?253:5)))return;
    durable=true;ticket=p;startWifi();
}
bool compare(unsigned seconds){
    if(!master||!encrypted||wifi||stationBusy()||probing||directProbe||lanRestart||alternate||setupAP||!buffers::expanded||trial||switching||runUntil||
        !corrections::linked()||!lastOk||millis()-lastOk>4500||roverStatus.revision<630||pendingBoot()||updating()||
        (seconds&&(seconds<30||seconds>7200)))return false;
    if(!usbLan&&!strcmp(accessConfig.wifi,setupWifi)){
        reason="Set a private hotspot password first, or use USB Ethernet on the base.";return true;
    }
    for(int i=0;i<extra;i++)if(used(i)&&(!list[i].fresh()||!list[i].boot||list[i].revision<630)){
        reason="Connect and update every registered rover first.";return true;
    }
    ticket={};ticket.seconds=seconds;ticket.id=esp_random()|1;ticket.network=usbLan?253:5;
    if(usbLan){
        uint8_t secret[16];esp_fill_random(secret,sizeof(secret));
        for(int i=0;i<16;i++)snprintf(ticket.password+2*i,3,"%02x",secret[i]);
    }else strlcpy(ticket.password,accessConfig.wifi,sizeof(ticket.password));
    for(int slot=0;slot<=extra;slot++){
        if(slot&&!used(slot-1))continue;
        ticket.slot=slot;
        if(!sendFrame(frame(WLAN_JOIN,bootId,ticket.id,receiverId(slot)),sizeof(ticket),&ticket,slot)){
            reason="A rover missed the invitation. Wait for automatic recovery.";return true;
        }
    }
    ticket.slot=0;
    if(!seconds){transition.begin(mask);joinDeadline=millis()+35000;}
    return startWifi();
}
void join(const Event& e){
    auto& h=e.h;
    if(!encrypted||updating()||switching)return;
    if(master){
        if(!wifi||!transition.saving||ticket.id!=h.seq||h.kind!=WLAN_ACK||h.id!=receiverId(e.slot))return;
        if(transition.returning!=(h.count==2))return;
        transition.heard|=1u<<e.slot;
        if(h.count==1)transition.saved|=1u<<e.slot;
        return;
    }
    if(h.kind==WLAN_SWITCH&&wifi&&ticket.id==h.seq&&h.count==bootId){
        sendFrame(frame(WLAN_ACK,bootId,ticket.id,2));return;
    }
    if(h.kind==WLAN_END&&wifi&&ticket.id==h.seq){stopWifi(false);return;}
    if(h.kind==WLAN_SAVE&&wifi&&ticket.id==h.seq&&!ticket.seconds&&h.count==bootId){
        if(!durable&&!persistLink(true))return;
        joinDeadline=0;reason="Direct Wi-Fi saved";
        sendFrame(frame(WLAN_ACK,bootId,ticket.id,1));return;
    }
    if(h.kind!=WLAN_JOIN||wifi||h.id!=lastId||!h.seq||h.count!=bootId||e.length!=sizeof(ticket))return;
    Invitation proposed;memcpy(&proposed,e.tag,sizeof(ticket));
    if(proposed.id!=h.seq||proposed.password[63]||strlen(proposed.password)<8||
        (proposed.network!=5&&proposed.network!=253)||
        (proposed.seconds&&(proposed.seconds<30||proposed.seconds>7200))||
        proposed.slot!=(roverNet==4?0:roverNet-5))return;
    ticket=proposed;joinDeadline=millis()+42000;startWifi();
}
void returnToNow(){
    if(!wifi)return;
    if(!durable){stopWifi();return;}
    transition.begin(mask);transition.returning=true;
    joinDeadline=millis()+8000;controlAt=millis();
    reason="Checking that all rovers can switch back";
}
void wifiTick(){
    if(!wifi)return;
    rateTick();
    if(ticket.seconds&&due(until)){stopWifi();return;}
    static uint32_t channelAt=0;
    if(!master&&due(channelAt)&&WiFi.status()==WL_CONNECTED){
        channelAt=millis()+500;
        auto channel=WiFi.channel();
        if(channelValid(channel)&&channel!=CHANNEL){
            CHANNEL=channel;prefs.putUShort("linkch",CHANNEL);
        }
    }
    // Do not interrupt the scan that WiFi.begin() just started.
    if(!master&&WiFi.status()!=WL_CONNECTED&&due(reconnectAt)){
        reconnectAt=millis()+7500;WiFi.reconnect();
    }
    for(int slot=0;slot<=(master?extra:0);slot++){
        if(slot&&!used(slot-1))continue;
        auto& s=sessions[slot];
        if(due(s.askAt)){
            s.askAt=millis()+(s.seen&&millis()-s.seen<4200?3500:400);
            emit(slot,nullptr,0,1,0);
        }
    }
    if(!durable&&joinDeadline&&due(joinDeadline)&&(!ticket.seconds||(!master&&!samples))){
        stopWifi();reason="Wi-Fi verification failed. ESP-NOW restored.";return;
    }
    if(master&&transition.returning){
        if(transition.ready()){stopWifi();return;}
        if(due(joinDeadline)){
            transition={};reason="Still on Wi-Fi. Bring all rovers back online and retry.";return;
        }
        if(due(controlAt)){
            for(int slot=0;slot<=extra;slot++)if(!slot||used(slot-1))
                sendFrame(frame(WLAN_SWITCH,bootId,ticket.id,receiverId(slot)),0,nullptr,slot);
            controlAt=millis()+450;
        }
        return;
    }
    if(ticket.seconds||durable||!due(controlAt))return;
    controlAt=millis()+500;
    if(!master){sendFrame(frame(WLAN_ACK,bootId,ticket.id,0));return;}
    if(!transition.ready())return;
    if(transition.complete()){
        if(persistLink(true)){transition={};reason="Direct Wi-Fi saved on all boards";}
        else {stopWifi();reason="Storage error. ESP-NOW restored.";}
        return;
    }
    for(int slot=0;slot<=extra;slot++){
        if(slot&&!used(slot-1))continue;
        if(!(transition.saved&(1u<<slot)))sendFrame(frame(WLAN_SAVE,bootId,ticket.id,receiverId(slot)),0,nullptr,slot);
    }
}
