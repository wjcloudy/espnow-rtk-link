#include <Arduino.h>
#include <driver/uart.h>
#include <driver/gpio.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include <esp_http_server.h>
#include "rtk_page.h"
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#if RANGE_N16R8
#include <mbedtls/gcm.h>
#endif
#include <mbedtls/ecdsa.h>
#include <atomic>
#include <WiFiUdp.h>
#include <lwip/netif.h>
#include <lwip/sockets.h>
#include <lwip/udp.h>
#include <esp_random.h>
#include <lwip/tcpip.h>
#include <lwip/lwip_napt.h>
#include <lwip/ip4_napt.h>
#include "board.h"
#include "pins.h"
#include "indicators.h"
#include <esp32-hal-rgb-led.h>
#include <esp32-hal-rmt.h>
int ledPin=RANGE_LED;
#if RANGE_N16R8
static uint8_t roverNet=4;
static bool fieldNet(uint32_t net){return net==0xc0a804u||(net>=0xc0a806u&&net<=0xc0a808u);}
#else
static constexpr uint8_t roverNet=4;
#endif
static std::atomic<unsigned> usbPeerMask{0};
#include "usb_ncm.h"
SET_LOOP_TASK_STACK_SIZE(16384);
bool verifyRollbackLater(){return true;}
#include <mbedtls/md.h>
#include "management.h"

// The primary pair shares one image. Additional S3 rovers have individual keys.
namespace {
#include "pair_config.h"
bool usbBridge=false;
bool setupAP=false, usbLan=false;
std::atomic<int> setupJob{0};
#include "button.h"
template<typename... Args> void logfUSB(const char* format,Args... args){
    if(usbBridge)return;
    Serial.printf(format,args...);
#if RANGE_USB_NCM
    if(UsbLan::terminal())UsbLan::serial.printf(format,args...);
#endif
}
void logLineUSB(const char* text){logfUSB("%s\r\n",text);}
Stream& dataPort(){
#if RANGE_USB_NCM
    // GPS injection uses CDC on S3. Keep binary traffic off the debug UART.
    return UsbLan::serial;
#else
    return Serial;
#endif
}
uint32_t lanRestart=0;
bool saveLan(bool wired);
volatile uint8_t CHANNEL=6;
constexpr uint32_t MAGIC = 0x31505245;
constexpr unsigned MAX_DATA = 230;
struct Mode { const char *name; wifi_phy_mode_t phy; wifi_phy_rate_t rate; };
constexpr Mode modes[] = {
    {"1m", WIFI_PHY_MODE_11B, WIFI_PHY_RATE_1M_L},
    {"6m", WIFI_PHY_MODE_11G, WIFI_PHY_RATE_6M},
    {"18m", WIFI_PHY_MODE_11G, WIFI_PHY_RATE_18M},
    {"lr500", WIFI_PHY_MODE_LR, WIFI_PHY_RATE_LORA_500K},
    {"lr250", WIFI_PHY_MODE_LR, WIFI_PHY_RATE_LORA_250K}
};
struct Power { const char *name; int8_t dbm; };
constexpr Power powers[] = {{"low",2}, {"normal",11}, {"high",15}, {"18",18}};
enum Kind : uint8_t { PING=1, PONG, CONFIRM, START, READY, DATA, FINISH, REPORT, LIGHT, LIT, AP_SET, AP_REPLY, REMOTE_SET, REMOTE_TEST, REMOTE_STOP, ACCEPT, CH_REQ,CH_ARM,CH_ARMED,CH_GO,CH_GOING,CH_PROBE,CH_FOUND,CH_SAVE,CH_SAVED,CH_WHERE,CH_HERE,LED_REQ,LED_SET,FW_BEGIN,FW_WRITE,FW_COMMIT,FW_REPLY,FW_ABORT,FW_STATUS,IP_REQUEST,IP_READY,IP_WANT,RP_IP_FRAGMENT,RT_CORRECTION,RT_SIM,RT_INFO,RT_SET,RT_ACK,WAN_REQUEST,WAN_REPORT,GPS_JOB,ACCESS_SYNC,ROVER_CONTROL,WLAN_JOIN,WLAN_END,GROUP_KEY,GROUP_READY,WLAN_SAVE,WLAN_ACK,WLAN_SWITCH };
struct Header {
    uint32_t magic, id, seq, count;
    uint8_t kind, mode, power;
    int8_t rssi;
};
struct Packet {Header h; uint8_t bytes[MAX_DATA];};
static_assert(sizeof(Header)==20 && offsetof(Packet,bytes)+MAX_DATA<=250);
// Optional heartbeat metadata. Older boards exchange header-only confirmations.
struct LinkInfo {
    uint32_t request;
    uint16_t revision;
    uint8_t saved,correcting;
};
static_assert(sizeof(LinkInfo)==8);
#if RANGE_N16R8
// Optional metadata carried by the normal echo. No additional telemetry stream.
struct RoverStatus { uint16_t revision,level; uint8_t independent,wired,walking,pin; };
static_assert(sizeof(RoverStatus)==8);
RoverStatus roverStatus{};
#endif
#if RANGE_N16R8
namespace fleet {
#include "wifi_rate.h"
constexpr int extra=3;
WifiRateTrial rateTrial;
std::atomic<unsigned> wifiMax{0};
std::atomic<bool> checkingRate{false};

constexpr uint8_t all[6]={255,255,255,255,255,255};
bool groupActive();
bool savedWifi();
void rotateGroup();
bool groupSend(Header,unsigned,const uint8_t*);
struct Member {uint8_t mac[6],auth[32],lmk[16];};
Member members[extra]{};
std::atomic<unsigned> mask{0};
std::atomic<bool> wifi{false};
unsigned reportRate(){return wifi?WifiRateTrial::code(wifiMax.load())<<6:0;}
void pump(TickType_t);
bool datagram(int,const uint8_t*,unsigned);
void installRate(esp_now_rate_config_t*);

bool hasLease();
bool reserved(uint16_t);
void routes(bool);
void nat(bool);
void distribute(const uint8_t*,unsigned,bool,uint32_t,bool);
bool transmitCorrection();

bool queuedIP();
bool sendNext();
void begin();
void tick();
esp_err_t api(httpd_req_t*);
int find(const uint8_t* mac){
    unsigned active=mask.load();
    for(int i=0;i<extra;i++)if((active&(1u<<i))&&!memcmp(mac,members[i].mac,6))return i+1;
    return 0;
}
}
#endif
#if RANGE_N16R8
struct TransferDiag {
    uint32_t failed,overflow,auth,stale,invalid,errors,peak;
};
TransferDiag testDiag{};
#endif
struct Event {
#if RANGE_N16R8
    uint8_t slot;bool multicast;
#endif
    Header h; int8_t signal; uint8_t length; uint8_t tag[230];};
#if RANGE_N16R8
namespace fleet {void groupRx(Event&);void groupControl(const Event&);void receive(const Event&);void join(const Event&);}
#endif
constexpr uint8_t ENC_OFF=128, ENC_ON=129;
volatile bool encrypted=true;
bool switching=false;
volatile bool tunnelActive=false;
extern std::atomic<unsigned> ipRx,ipTx,ipDrops;
bool updating(); void setTunnelRequest(bool);
void stationEvent(const Event&);
void syncAccess(const Event&);
bool stationBusy();
bool stationQueue(const char*);
void stationJson(char*,size_t);
bool broadScan();
void correctionEvent(const Event&);
bool ipAllowed();
bool correctionsEnabled();
esp_err_t correctionPage(httpd_req_t*);
esp_err_t correctionGet(httpd_req_t*);
esp_err_t correctionPost(httpd_req_t*);
void acceptIP(const Event& e);
esp_err_t otaPost(httpd_req_t*);
esp_err_t cancelRelay(httpd_req_t*);
esp_err_t identityDigest(httpd_req_t*);
bool pendingBoot();int phaseCode();unsigned otaProgress();
const char* encName(){return encrypted?"on":"off";}
bool isSecurity(uint32_t n){return n==ENC_ON||n==ENC_OFF;}
uint32_t linkMagic(){return MAGIC ^ (uint32_t(CHANNEL)<<24) ^ (encrypted?0u:0x00400000u);}
bool signedChange(const Header& h){return h.kind>=FW_BEGIN||h.kind==LED_REQ||h.kind==LED_SET||(h.kind>=CH_REQ && h.kind<=CH_HERE && isSecurity(h.seq));}
// Separate pair key for encryption-change requests and acknowledgements.
// Keep the normal speed-test packet size and rate path unchanged.
bool controlTag(const Header& h,uint8_t* tag,const uint8_t* extra=nullptr,unsigned n=0,int slot=0){
    const uint8_t* key=authKey;
#if RANGE_N16R8
    if(slot)key=fleet::members[slot-1].auth;
#endif
    const auto *hash=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    uint8_t result[32];
    if(n>214)return false;
    uint8_t buffer[234];memcpy(buffer,&h,sizeof(h));
    if(n)memcpy(buffer+sizeof(h),extra,n);
    if(!hash||mbedtls_md_hmac(hash,key,sizeof(authKey),buffer,sizeof(h)+n,result)!=0)return false;
    memcpy(tag,result,16);return true;
}
struct Sent {bool ack; int rate;};
QueueHandle_t inbox, done;
bool master;
const uint8_t *peer;
const char *role;
uint8_t mode=0, powerIdx=1;
int8_t cap=0;
uint32_t bootId, seq=0, successes=0, attempts=0, nextPing=0, ledUntil=0;
bool ledOn=false;
uint16_t intervalMs=1000;
constexpr unsigned PWM_HZ=5000, PWM_BITS=10;
bool localLamp=false;
uint16_t brightness=50; // per mille
unsigned ledDuty(){return min(1023u,(brightness*1024u+500u)/1000u);}
// ESP-NOW frame bytes including RangePair headers and authentication.
std::atomic<uint32_t> radioReceived{0};
uint32_t radioDelivered=0;
int lastRate=-1;
const char *rateName(int actual) {
#if RANGE_N16R8
    if(fleet::wifi)return "auto";
#endif
    for (const Mode &m : modes) if (int(m.rate)==actual) return m.name;
    return "other";
}
Preferences prefs;
bool valid(uint8_t m, uint8_t p) {return m<std::size(modes) && p<std::size(powers);}
bool due(uint32_t at) {return int32_t(millis()-at)>=0;}
#include "lights.h"
void received(const esp_now_recv_info_t *info, const uint8_t *buf, int len) {
    if(len<20||len>250)return;
    Event e{};
#if RANGE_N16R8
    if(memcmp(info->des_addr,master?MASTER:ROVER,6)){
        if(master||!encrypted||memcmp(info->des_addr,fleet::all,6))return;
        e.multicast=true;
    }
    if(memcmp(info->src_addr,peer,6)){
        if(!master||!encrypted||!(e.slot=fleet::find(info->src_addr)))return;
    }
    if(fleet::wifi)return;
#else
    if(memcmp(info->des_addr,master?MASTER:ROVER,6)||memcmp(info->src_addr,peer,6))return;
#endif
    memcpy(&e.h,buf,sizeof(Header));
    if (e.h.magic!=linkMagic() || !valid(e.h.mode,e.h.power)) return;
    e.signal=info->rx_ctrl->rssi;
    e.length=len-sizeof(Header);
#if RANGE_N16R8
    if(e.multicast&&e.h.kind!=RT_SIM&&e.h.kind!=RT_CORRECTION)return;
    if(e.h.kind==PONG&&e.length==sizeof(RoverStatus))memcpy(e.tag,buf+sizeof(Header),e.length);
#endif
    if(e.h.kind==CONFIRM&&e.length==sizeof(LinkInfo))memcpy(e.tag,buf+sizeof(Header),e.length);
    if(signedChange(e.h)){
        if(e.length<16)return;
        memcpy(e.tag,buf+sizeof(Header),e.length);
    }
    if(xQueueSend(inbox,&e,0)==pdTRUE)radioReceived.fetch_add(len,std::memory_order_relaxed);
}
bool nextEvent(Event& e,TickType_t ticks){
    int slot=0;
#if RANGE_N16R8
    if(fleet::wifi){fleet::pump(std::min(ticks,TickType_t(1)));ticks=0;}
#endif
    if(!xQueueReceive(inbox,&e,ticks)||e.h.magic!=linkMagic())return false;
#if RANGE_N16R8
    if(e.multicast){fleet::groupRx(e);return false;}
    slot=e.slot;
    if(slot&&(!(fleet::mask&(1u<<(slot-1)))||!encrypted))return false;
    if(slot&&!signedChange(e.h)){fleet::receive(e);return false;}
#endif
    if(!signedChange(e.h)){lights::received();return true;}
    uint8_t expected[16],diff=0;
    if(e.length<16)return false;
    e.length-=16;
    if(!controlTag(e.h,expected,e.tag+16,e.length,slot))return false;
    for(size_t i=0;i<sizeof(expected);i++)diff|=expected[i]^e.tag[i];
    if(diff)return false;
    lights::received();
    if(e.length)memmove(e.tag,e.tag+16,e.length);
#if RANGE_N16R8
    if(e.h.kind==GROUP_KEY||e.h.kind==GROUP_READY){fleet::groupControl(e);memset(e.tag,0,sizeof(e.tag));return false;}
    if(e.h.kind==WLAN_JOIN||e.h.kind==WLAN_END||e.h.kind==WLAN_SAVE||e.h.kind==WLAN_ACK||e.h.kind==WLAN_SWITCH){
        fleet::join(e);memset(e.tag,0,sizeof(e.tag));return false;
    }
    if(slot){fleet::receive(e);return false;}
#endif
    if(e.h.kind==ACCESS_SYNC||e.h.kind==WAN_REQUEST||e.h.kind==WAN_REPORT){
        stationEvent(e);syncAccess(e);memset(e.tag,0,sizeof(e.tag));return false;
    }
    if(e.h.kind>=RT_CORRECTION){correctionEvent(e);return false;}
    if(e.h.kind==RP_IP_FRAGMENT){acceptIP(e);return false;}
    return true;
}
void sent(const esp_now_send_info_t *info, esp_now_send_status_t result) {
    Sent s{result==ESP_NOW_SEND_SUCCESS,info?int(info->rate):-1};
    xQueueSend(done,&s,0);
}
bool configure(uint8_t m, uint8_t p) {
    if (!valid(m,p)) return false;
    esp_now_rate_config_t cfg{};
    cfg.phymode=modes[m].phy;
    cfg.rate=modes[m].rate;
    esp_err_t err=ESP_OK;
#if RANGE_N16R8
    if(!fleet::wifi)
#endif
    err=esp_now_set_peer_rate_config(peer,&cfg);
    if (!err) err=esp_wifi_set_max_tx_power(powers[p].dbm*4);
    if (!err) err=esp_wifi_get_max_tx_power(&cap);
    if (err) {
        logfUSB("Radio setup failed: %s\n",esp_err_to_name(err));
        return false;
    }
#if RANGE_N16R8
    if(master&&!fleet::wifi)fleet::installRate(&cfg);
#endif
    mode=m; powerIdx=p;
    return true;
}
Header frame(Kind kind,uint32_t id,uint32_t n=0,uint32_t count=0,int8_t rssi=0) {
    return {linkMagic(),id,n,count,kind,mode,powerIdx,rssi};
}
// Wait for one MAC completion at a time. All radio work and I/O runs outside Wi-Fi callbacks.
bool sendNow(const uint8_t* dest,const uint8_t* data,unsigned bytes){
    esp_err_t err=esp_now_send(dest,data,bytes);
    if (err) {delay(2); return false;}
    Sent s{};
    if (!xQueueReceive(done,&s,pdMS_TO_TICKS(1000))) {
        logLineUSB("Radio callback timeout, restarting");
        Serial.flush();
        ESP.restart();
        return false;
    }
    lastRate=s.rate;
    if(s.ack)radioDelivered+=bytes;
    return s.ack;
}
bool sendFrame(Header h, unsigned length=0,const void* extra=nullptr,int slot=0) {
    if(broadScan())return false;
    static Packet packet{};
    packet.h=h;
    if(signedChange(h)){
        if(length>214||(length&&!extra))return false;
        if(length)memcpy(packet.bytes+16,extra,length);
        if(!controlTag(h,packet.bytes,packet.bytes+16,length,slot))return false;
        length+=16;
#if RANGE_N16R8
    }else if(fleet::wifi&&extra&&(h.kind==REPORT||h.kind==FINISH)&&length<=MAX_DATA){
        memcpy(packet.bytes,extra,length);
    }else if(h.kind==PONG&&extra&&length==sizeof(RoverStatus)){
        memcpy(packet.bytes,extra,length);
#endif
    }else if(h.kind==CONFIRM&&extra&&length==sizeof(LinkInfo)){
        memcpy(packet.bytes,extra,length);
    }else if (length) {
        for(unsigned i=0;i<length;i++) packet.bytes[i]=uint8_t(i+h.seq);
    }
    auto dest=peer;
#if RANGE_N16R8
    if(fleet::wifi)return fleet::datagram(slot,(const uint8_t*)&packet,sizeof(h)+length);
    if(slot)dest=fleet::members[slot-1].mac;
#endif
    return sendNow(dest,(const uint8_t*)&packet,sizeof(h)+length);
}
bool exchange(Header request,Kind reply,Event &out,unsigned ms=180) {
    uint32_t until=millis()+ms;
#if RANGE_N16R8
    if(request.kind==FINISH&&fleet::wifi)sendFrame(request,sizeof(testDiag.failed),&testDiag.failed);
    else
#endif
    sendFrame(request);
    while (!due(until)) {
        tickLed();
        if (nextEvent(out,pdMS_TO_TICKS(5)) &&
            out.h.kind==reply && out.h.id==request.id && out.h.seq==request.seq &&
            out.h.mode==mode && out.h.power==powerIdx) return true;
    }
    return false;
}
uint8_t measuredMode(){
#if RANGE_N16R8
    if(fleet::wifi)return 5;
#endif
    return mode;
}
const char* modeLabel(){return measuredMode()==5?"wifi":modes[mode].name;}
void networkView(int& state,bool& sharing);
#ifndef RANGE_N16R8
#define RANGE_N16R8 0
#endif
#include "field.h"
bool trial=false,storeTrial=false;
uint32_t trialRequest=0;
uint8_t prevMode,prevPower;
uint16_t prevInterval;
unsigned misses=0;
bool persistRadio(){
    return prefs.putUShort("radio",(mode<<8)|powerIdx)==2 && prefs.putUShort("interval",intervalMs)==2;
}
#include "channel.h"
#include "air_update.h"
uint8_t forwardMask=0;
void portRules(bool enable);
#include "air_network.h"
#if RANGE_N16R8
bool tunnelSettled(){return !requestTunnel&&!tunnelActive;}
#endif
#include "probe.h"
uint32_t uartSeenAt=0;
#if RANGE_N16R8
#include "forward.h"
#include "caster.h"
#endif
#include "rtk.h"
#include "uplink.h"
#if RANGE_N16R8
#include "fleet.h"
#endif
void networkView(int& state,bool& sharing){
    state=wan::fresh()?int(wan::info.state):-1;
    sharing=state==wan::Online&&shared&&tunnelActive;
}
// The lwIP port map is global. Keep its lifetime inside the NAPT lifetime.
// Rules can only be edited with the tunnel down.
uint32_t mapIP=0,mapMask=0;
forwards::Rules installed{};
void portRules(bool enable){
    static uint32_t checkAt=0;
    uint32_t ip=0,mask=0;
    if(enable){
        if(!due(checkAt))return;
        checkAt=millis()+750;
        ip=uint32_t(WiFi.localIP());mask=uint32_t(WiFi.subnetMask());
        if(ip==mapIP&&mask==mapMask)return;
        LOCK_TCPIP_CORE();
    }else checkAt=0; // Shutdown caller holds the TCP/IP lock.
#if RANGE_N16R8
    for(auto port:fleet::registry.port)if(port)ip_portmap_remove(6,port);
#endif
    for(const auto& f:installed.list)if(f.proto)ip_portmap_remove(f.transport(),f.outside);
    installed={};forwardMask=0;mapIP=ip;mapMask=mask;
    if(enable&&ip&&mask&&air.napt){
        for(unsigned i=0;i<forwards::slots;i++){
            const auto& f=wan::saved.rules.list[i];
            #if RANGE_N16R8
            if(f.slot()&&!fleet::used(f.slot()-1))continue;
#endif
            if(f.proto&&ip_portmap_add(f.transport(),ip,f.outside,uint32_t(IPAddress(192,168,f.subnet(),f.host)),f.inside)){
                installed.list[i]=f;forwardMask|=1u<<i;
            }
        }
    }
#if RANGE_N16R8
    if(enable&&ip&&mask&&air.napt)for(int i=0;i<fleet::extra;i++){
        auto port=fleet::registry.port[i];
        if(port&&fleet::used(i))ip_portmap_add(6,ip,port,uint32_t(IPAddress(192,168,6+i,1)),443);
    }
#endif
    if(enable)UNLOCK_TCPIP_CORE();
    wan::sendAt=millis();
}
// Fresh signed WAN reports acknowledge the saved generation. Send a new
// profile only across an encrypted link and bind it to the current nonce.
void syncAccess(const Event& e){
    if(!encrypted||updating()||directProbe||setupAP)return;
    const auto &h=e.h;
    if(!master&&h.kind==WAN_REPORT&&accessConfig.generation&&
       h.seq!=accessConfig.generation&&wan::fresh()&&h.id==lastId&&!wan::waitRemote){
        sendFrame(frame(ACCESS_SYNC,h.id,accessConfig.generation,wan::info.nonce),
                  sizeof(accessConfig),&accessConfig);
    }else if(master&&h.kind==ACCESS_SYNC&&h.id==bootId&&h.count==wan::info.nonce&&
             h.seq!=accessConfig.generation&&e.length==sizeof(AccessConfig)){
        AccessConfig change;
        memcpy(&change,e.tag,sizeof(change));
        if(change.generation==h.seq&&validAccess(change)&&
           prefs.putBytes("access",&change,sizeof(change))==sizeof(change)){
            bool rotate=apMaster&&strcmp(accessConfig.wifi,change.wifi);
#if RANGE_USB_NCM
            if(management::homeIP||management::localBase)management::stop(&server);
#endif
            accessConfig=change;management::initial=false;
            memcpy(management::expected,change.web,32);
            if(rotate&&!rekeyHotspot()){
                logLineUSB("ERROR base hotspot key change, stopping tunnel");
                setTunnelRequest(false);
            }
            wan::info.nonce=esp_random()|1;
            wan::sendAt=millis();
        }
    }
}
indicator::Report lights::report(){
    uint32_t now=millis();
    indicator::Report r{};
    r.config=config;
    if(uint32_t(now-confirmed)>=uint32_t(3*intervalMs+450))signalDb=0;
    if(now-msmAt>=5000)msm=-1;
    if(!gga.fresh(now))gga.fix=gga.used=-1;
    r.signal=signalDb;r.fix=gga.fix;r.used=gga.used;r.observed=msm;
    r.services=(corrections::uartReady?1:0)|(tunnelActive?2:0)|((runUntil||benchmarkActive||updating()||switching||probing)?4:0);
    r.age=!corrections::uartReady?255:!data?254:std::min<uint32_t>(254,(now-dataAt)/1000);
    if(r.age>=254)data=false;
    return r;
}
int phaseCode(){return phase.load();}
unsigned otaProgress(){return percent.load();}
void status() {
    logfUSB("%s mac=%s peer=%02x:%02x:%02x:%02x:%02x:%02x ch=%u mode=%s power=%s cap=%.2fdBm led=IO%d OK=%lu/%lu fw=2 build=6 rev=638 netver=3 tunnel=%u uplink=%u setup=%u enc=%s ledpermil=%u interval=%u pwm=%luHz duty=%lu/1024 uptime=%lus heap=%u largest=%u %s lan=%s expanded=%u routeflags=%u transport=%s wifimax=%u\n",
        role,WiFi.macAddress().c_str(),peer[0],peer[1],peer[2],peer[3],peer[4],peer[5],
        CHANNEL,modes[mode].name,powers[powerIdx].name,cap*0.25,ledPin,successes,attempts,
        tunnelActive,uplink,setupAP,encName(),brightness,intervalMs,ledcReadFreq(ledPin),ledcRead(ledPin),millis()/1000,ESP.getFreeHeap(),ESP.getMaxAllocHeap(),boardTag,usbLan?"usb":"wifi",unsigned(buffers::expanded),
#if RANGE_N16R8
        routeFlags.load(),fleet::wifi?"wifi":"espnow",fleet::wifiMax.load()
#else
        0u,"espnow",0u
#endif
    );
}
void heartbeat() {
    nextPing=millis()+intervalMs;
    attempts++;
    Event e{};
    uint32_t start=micros();
    if (exchange(frame(PING,bootId,++seq,intervalMs),PONG,e,
#if RANGE_N16R8
        fleet::mask&&(!lastOk||millis()-lastOk>4200)?18:180
#else
        180
#endif
        )) {
        uint32_t elapsed=micros()-start;
        successes++;lastOk=millis();
#if RANGE_N16R8
        roverStatus={};
        if(e.length==sizeof(roverStatus))memcpy(&roverStatus,e.tag,sizeof(roverStatus));
        rtt=elapsed;down=e.h.rssi;up=e.signal;confirmedSeq=seq;
        if(live){
            uint32_t missed=lastSeq&&seq>lastSeq?seq-lastSeq-1:0;
            lastSeq=seq;
            roverFlags=e.h.count>>8;
            addPoint({lastOk,seq,elapsed,missed,e.h.rssi,e.signal,measuredMode(),powerIdx,0,CHANNEL,encrypted});
        }
#endif
        lights::ping(e.signal);
        int tx=lastRate;
        // Repeat the result on later confirmations in case the first is lost.
        if(trial){
            baseInfo.request=trialRequest;
            baseInfo.saved=storeTrial?(persistRadio()?1:2):0;
        }
        baseInfo.revision=RELEASE_ID;
        baseInfo.correcting=correctionsEnabled();
        LinkInfo report=baseInfo;
#if RANGE_N16R8
        // Only new peers understand the upper bits. Keep the heartbeat eight bytes.
        publishRoute();
        if(roverStatus.revision>=628&&encrypted)report.correcting|=uint8_t((routeFlags.load()<<1)|fleet::reportRate());
        if(fleet::wifi)fleet::rateTrial.confirmed(0,millis());
#endif
        bool confirm=sendFrame(frame(CONFIRM,bootId,seq,elapsed,e.signal),sizeof(report),&report);
        logfUSB("PING %lu OK %s %s down=%ddBm up=%ddBm rtt=%.2fms confirm=%u ok=%lu/%lu last_tx=%s rover_cap=%.2fdBm ap=%u ap_saved=%u clients=%u rover_ledpermil=%d enc=%s ch=%u tunnel=%u iptx=%u iprx=%u ipdrop=%u probe=%u\n",
            seq,modeLabel(),powers[powerIdx].name,e.h.rssi,e.signal,elapsed/1000.,confirm,successes,attempts,rateName(tx),(e.h.count&255)*0.25,(e.h.count>>8)&1,(e.h.count>>9)&1,(e.h.count>>10)&63,int(e.h.count>>16)-1,encName(),CHANNEL,tunnelActive,ipTx.load(),ipRx.load(),ipDrops.load(),int(probing.load()));
        // Only send a separate setting when the rover reports a different duty.
        if((e.h.count>>16)&&((e.h.count>>16)-1)!=brightness)
            sendFrame(frame(LED_SET,bootId,seq,brightness));
        if(trial){
            trial=false;
            if(storeTrial)logLineUSB(baseInfo.saved==1?"Saved on master":"ERROR save failed");
            status();
        }
    } else {
        logfUSB("PING %lu MISS %s %s ok=%lu/%lu enc=%s\n",seq,modeLabel(),powers[powerIdx].name,successes,attempts,encName());
        if(trial&&++misses>=4){
            trial=false;configure(prevMode,prevPower);intervalMs=prevInterval;
            logLineUSB("ERROR phone settings rolled back after 4 misses");status();
        }
    }
}

void receiveRover(const Event &e) {
    static uint32_t session=0,last=0,unique=0,pingId=0,pingSeq=0,deadline=0;
    static unsigned size=0;
#if RANGE_N16R8
    static bool feedback=false;
    static unsigned reported=0;
#endif
    const auto &h=e.h;
    if(h.kind>=FW_BEGIN&&h.kind<=FW_STATUS){incomingOTA(e);return;}
    if(h.kind==IP_READY||h.kind==IP_WANT){
        uint32_t dns=0;
        if(e.length==sizeof(dns))memcpy(&dns,e.tag,sizeof(dns));
        tunnelControl(h,dns);return;
    }
    if(updating())return;
    if(tunnelActive&&(h.kind==CH_ARM||h.kind==START||h.kind==AP_SET))return;
    if(roverChannel(h)||sw.id)return;
    if(h.kind==ACCEPT){
        if(waiting&&h.id==pending.id){
            waiting=false;
            if(h.count==0)message(pending.kind==REMOTE_TEST&&baseInfo.correcting?"Pause RTCM or use TCP/UDP echo in the tunnel.":"Master rejected the request");
            else if(pending.kind==LED_REQ){
                if(localLamp&&prefs.putBool("lampLocal",false)!=1){message("LED follow setting failed");return;}
                localLamp=false;message(saveBrightness(pending.seq)?"LED brightness saved on both boards":"LED save failed");
            }
            else if(pending.kind==REMOTE_SET)message("Master accepted. Checking the new link...");
            else message("Master accepted the request");
        }
        return;
    }
    if(h.kind==LED_SET){
        if(localLamp)return;
        if(h.id==lastId&&h.seq==lastSeq&&h.count<=1000){
            bool ok=saveBrightness(h.count);
            if(pending.kind==LED_REQ&&pending.seq==h.count){pending={};waiting=false;}
            message(ok?"LED brightness saved on both boards":"Rover LED save failed");
        }
        return;
    }
    if(h.kind==AP_SET){
        sendFrame(frame(AP_REPLY,h.id,h.seq));
        scheduleAP(h.count&1,h.count&2);return;
    }
    if (h.kind==PING || h.kind==START || h.kind==LIGHT) {
        if ((mode!=h.mode || powerIdx!=h.power) && !configure(h.mode,h.power)) return;
    } else if (mode!=h.mode || powerIdx!=h.power) return;
    switch(h.kind) {
    case LIGHT:
        pulse(3000);
        delay(2);  // Read the duty after the next LEDC timer rollover.
        sendFrame(frame(LIT,h.id,h.seq,ledcRead(ledPin)));
        break;
    case PING: {
        finishPoint();
        uint32_t gap=0;
        if(lastId!=h.id){baseInfo={};confirmedSeq=lastOk=0;attempts=successes=lost=0;lastSeq=0;lastId=h.id;}
        if(lastSeq && h.seq>lastSeq)gap=h.seq-lastSeq-1;
        lost+=gap;lastSeq=h.seq;
        if(h.count>=250&&h.count<=2000)intervalMs=h.count;
        lastRx=millis();
        point={lastRx,h.seq,0,gap,e.signal,0,measuredMode(),powerIdx,0,CHANNEL,encrypted};openPoint=true;
        if(runUntil){runUntil=0;message("Test interrupted. Check the master.");}
        attempts++;
        pingId=h.id; pingSeq=h.seq; deadline=millis()+450;
        Header reply=frame(PONG,h.id,h.seq,(uint8_t)cap|(apFlags()<<8)|(localLamp?0u:((uint32_t(brightness)+1)<<16)),e.signal);
#if RANGE_N16R8
        RoverStatus info{RELEASE_ID,uint16_t(brightness),uint8_t(localLamp),uint8_t(usbLan),uint8_t(book->running),uint8_t(ledPin)};
        sendFrame(reply,sizeof(info),&info);
#else
        sendFrame(reply);
#endif
        logfUSB("RX %lu %s %s down=%ddBm last_tx=%s\n",h.seq,modeLabel(),powers[powerIdx].name,e.signal,rateName(lastRate));
        break;
    }
    case CONFIRM:
        if (h.id==pingId && h.seq==pingSeq && !due(deadline)) {
            deadline=millis(); lights::ping(point.down); successes++;
            confirmedSeq=h.seq;
            if(e.length==sizeof(baseInfo))memcpy(&baseInfo,e.tag,sizeof(baseInfo));
            else baseInfo={};
#if RANGE_N16R8
            routeFlags=encrypted?(baseInfo.correcting>>1)&31:0;
            if(fleet::wifi)fleet::wifiMax=fleet::WifiRateTrial::decode(baseInfo.correcting>>6);
            baseInfo.correcting&=1;
#endif
            lastOk=millis();down=point.down;up=h.rssi;rtt=h.count;
            point.up=h.rssi;point.us=h.count;finishPoint();
            if(pending.kind==REMOTE_SET&&!waiting){
                if(h.mode==pending.mode&&h.power==pending.power&&intervalMs==(pending.count&65535))
                    message(baseInfo.saved==2?"Rate active, but the base could not save it.":"Radio link confirmed");
                else message("Requested settings not active. Check the current rate.");
                pending.kind=0;
            }
            logfUSB("CONFIRMED %lu LED IO%d\n",h.seq,ledPin);
        }
        break;
    case START:
        if (!h.id || h.count<1 || h.count>MAX_DATA) return;
        session=h.id; last=unique=0; size=h.count;
#if RANGE_N16R8
        feedback=fleet::wifi&&h.rssi==-1;reported=0;
        if(fleet::wifi)fleet::reader::beginRun();
#endif
        runUntil=millis()+65000;
        if(waiting&&pending.kind==REMOTE_TEST)waiting=false;
        message("Measuring payload delivery");
        sendFrame(frame(READY,session));
        break;
    case DATA:
        // Count each accepted sequence once. Progress reports never retransmit test data.
        if (h.id==session && h.seq>last && e.length==size) {
            last=h.seq;
            unique++;
#if RANGE_N16R8
            if(feedback&&last-reported>=4){
                sendFrame(frame(READY,session,last,unique));
                reported=last;
            }
#endif
        }
        break;
    case FINISH:
        if (h.id==session && session && h.seq>=last) {
#if RANGE_N16R8
            if(fleet::wifi){
                uint32_t failed=0;
                if(e.length==sizeof(failed))memcpy(&failed,e.tag,sizeof(failed));
                testDiag=fleet::reader::report(failed);
                sendFrame(frame(REPORT,session,h.seq,unique),sizeof(testDiag),&testDiag);
            }else
#endif
            sendFrame(frame(REPORT,session,h.seq,unique,e.signal));
            runUntil=0;testEncrypted=encrypted;testMode=measuredMode();resultId=h.id;testUs=h.count;testBytes=size;testSent=h.seq;testRx=unique;
            message("Transfer finished");
            logfUSB("TEST received=%lu/%lu payload=%uB\n",unique,h.seq,size);
        }
        break;
    default: break;
    }
}
#include "pacer.h"
void benchmark(unsigned seconds,unsigned size,int rate=0) {
#if RANGE_N16R8
    if(fleet::checkingRate||fleet::transition.saving){logLineUSB("ERROR wait for link verification");return;}
#endif
    if(correctionsEnabled()){logLineUSB("ERROR disable RTCM for raw benchmarks or use probe tcp/udp");return;}
    uint32_t id=esp_random()|1;
    Event e{};
    auto control=[&](Header h,Kind reply) {
        for(int i=0;i<5;i++) if (exchange(h,reply,e,300)) return true;
        return false;
    };
    const bool paced=measuredMode()==5&&rate>=0;
    TestPacer pace(size,rate>0?unsigned(rate):0);
    if (!control(frame(START,id,0,size, paced?-1:0),READY)) {
        logLineUSB("ERROR no test handshake. Heartbeats will resume.");
        return;
    }
    logfUSB("START %s %s %us %uB (send x to stop)\n",modeLabel(),powers[powerIdx].name,seconds,size);
    Serial.flush();
    uint32_t n=0,acks=0,begin=micros(),elapsed=0;
    bool stopped=false;
    lights::benchmarkActive=true;
    do {
        if (Serial.available() && tolower(Serial.read())=='x') {stopped=true; break;}
#if RANGE_N16R8
        if(jobs){
            Job j;
            if(xQueueReceive(jobs,&j,0)&&j.op==8){stopped=true;break;}
        }
#endif
        Event cmd{};
        bool have=nextEvent(cmd,0);
        if(have&&cmd.h.kind==REMOTE_STOP){
            sendFrame(frame(ACCEPT,cmd.h.id,0,1));stopped=true;break;
        }
        if(paced){
            if(have&&cmd.h.kind==READY&&cmd.h.id==id)pace.progress(cmd.h.seq,cmd.h.count,n);
            uint32_t now=micros();
            elapsed=now-begin;
            if(!pace.ready(now,n)){
                if(n-pace.ack>=8||pace.period-(now-pace.last)>1400)vTaskDelay(1);
                else delayMicroseconds(35);
                tickLed();continue;
            }
            pace.last=now;
        }
        if (sendFrame(frame(DATA,id,++n),size)) acks++;
        else if(paced)pace.slow();
#if RANGE_N16R8
        // UDP is nonblocking. Give the idle task time during a long run,
        // including when the network's transmit queue is full.
        if(fleet::wifi&&!(n&31))vTaskDelay(1);
#endif
        tickLed();
        elapsed=micros()-begin;
    } while (elapsed<seconds*1000000UL);
    lights::benchmarkActive=false;
#if RANGE_N16R8
    routeAfterTask();
#endif
    int tx=lastRate;
#if RANGE_N16R8
    testDiag={};testDiag.failed=n-acks;
#endif
    const char* accepted=measuredMode()==5?"udp_queued":"mac_ack";
    if (!control(frame(FINISH,id,n,elapsed),REPORT) || e.h.count>n || !n) {
        logfUSB("ERROR no valid receiver report. sent=%lu %s=%lu\n",n,accepted,acks);
    } else {
        uint32_t rx=e.h.count;
#if RANGE_N16R8
        if(fleet::wifi){
            if(e.length==sizeof(testDiag)){
                memcpy(&testDiag,e.tag,sizeof(testDiag));
                testDiag.failed=n-acks;
                logfUSB("DIAG tx_failed=%lu missing_after_queue=%lu overflow=%lu auth=%lu stale=%lu invalid=%lu rx_errors=%lu peak=%lu capacity=%u pace_us=%u\n",
                    n-acks,acks>=rx?acks-rx:0,testDiag.overflow,testDiag.auth,testDiag.stale,testDiag.invalid,
                    testDiag.errors,testDiag.peak,fleet::reader::depth,pace.period);
            }else logLineUSB("DIAG rover_report=unavailable");
        }
        resultId=id;testSent=n;testRx=rx;testBytes=size;testUs=elapsed;testMode=measuredMode();testEncrypted=encrypted;
        message("Receiver report verified");
#endif
        logfUSB("GOAL under_0.1pct=%u missing=%lu pacing=%s ceiling=%d\n",
                unsigned(!stopped&&TestPacer::passes(n,rx)),n-rx, paced?"adaptive":measuredMode()==5?"max":"mac",pace.floorUs?rate:0);
        logfUSB("RESULT mode=%s power=%s cap=%.2fdBm payload=%uB time=%.3fs sent=%lu %s=%lu received=%lu loss=%.4f%% goodput=%.2fkbps fps=%.1f last_tx=%s code=0x%02x enc=%s%s\n",
            modeLabel(),powers[powerIdx].name,cap*0.25,size,elapsed/1e6,n,accepted,acks,rx,
            (n-rx)*100./n,rx*8000.*size/elapsed,rx*1e6/elapsed,rateName(tx),tx,encName(),stopped?" stopped":"");
    }
    nextPing=millis()+150;
}
#include "master.h"
#include "home_console.h"
void help() {
    if(RANGE_USB_NCM)logLineUSB("lan usb | lan wifi (save and restart) | homeweb on|off (base)");
    logLineUSB("wifi scan|pause|resume|forget | rtk | rtk set BASE_BAUD_OR_0 IP_KBPS [ROVER_BAUD] | rtk test COUNT | status | led (3s) | resetstats | hotspot on|off [save] | help");
    if (master) logLineUSB("mode 1m|6m|18m|lr500|lr250 | power low|normal|high|18\n"
        "low=2 normal=11 high=15 18=18 dBm caps. Check antenna gain and local limits.\n"
        "probe auth|web|wifi|client|tcp|udp|rtk|rtktcp|scan | tunnel on|off | brightness 0..100 (percent, saved) | interval 250..2000 (ms) | channel 1..11 confirm | encryption on|off confirm | lights (both) | test [seconds 1..60] [bytes 1..230] [Wi-Fi auto|max|kbps] | linkstats | save | defaults (RAM only)");
    else logLineUSB("Radio follows the master. Send test and mode commands to the master.");
}
bool saveLan(bool wired){
#if RANGE_N16R8
    if(master&&fleet::wifi)return false;
#endif
#if RANGE_USB_NCM
    if(lanRestart||setupAP||usbBridge||updating()||pendingBoot()||probing||stationBusy()||
       tunnelActive||switching||runUntil||(!master&&(book->running||waiting||apAt)))return false;
    if(!master&&!wired&&prefs.putBool("ap",true)!=1)return false;
    if(prefs.putBool("wired",wired)!=1)return false;
    lanRestart=millis()+1800;
    return true;
#else
    return false;
#endif
}
void command(char *line) {
#if RANGE_N16R8
    if(master&&!strcmp(line,"fleet")){logfUSB("FLEET %s\n",fleet::snapshot);return;}
    if(!strcmp(line,"link espnow")){
        if(!updating()&&!runUntil&&!pendingBoot())fleet::stopWifi();
        logLineUSB(fleet::reason);return;
    }
    if(master&&!strncmp(line,"wifimax ",8)){
        fleet::Change j{};
        if(fleet::parseChange(line,j))fleet::applyChange(j);
        else {logLineUSB("Use wifimax 0, 11 or 54");return;}
        logfUSB("WIFIMAX %s\n",fleet::reason);return;
    }
    if(!strcmp(line,"http on confirm")||!strcmp(line,"http off")){
        if(!buffers::expanded||setupAP||updating())logLineUSB("HTTP unavailable");
        else{httpChange=line[6]=='n'?1:-1;logLineUSB("HTTP change queued");}
        return;
    }
    if(!strcmp(line,"tlsstats")){
        logfUSB("TLS running=%u slots=%u active=%u opened=%u records_psram=%u fallbacks=%u heap=%u largest=%u\n",
            unsigned(server!=nullptr),management::tlsCapacity.load(),management::tlsActive.load(),
            management::tlsOpened.load(),buffers::tlsRecords.load(),buffers::tlsFallbacks.load(),
            ESP.getFreeHeap(),ESP.getMaxAllocHeap());
        return;
    }
    if(!strcmp(line,"linkstats")){fleet::reader::print();return;}
    if(master&&!strcmp(line,"link wifi")){
        fleet::Change j{};j.action=fleet::Change::Mode;j.duration=1;
        fleet::applyChange(j);logLineUSB(fleet::reason);return;
    }
    if(master&&!strncmp(line,"compare ",8)){
        fleet::Change j{};
        if(fleet::parseChange((String("wifi ")+(line+8)).c_str(),j))fleet::applyChange(j);
        logLineUSB(fleet::reason);return;
    }
#endif
#if RANGE_USB_NCM
    if(!strcmp(line,"lan wifi")||!strcmp(line,"lan usb")){
        bool wired=!strcmp(line,"lan usb");
        if(!saveLan(wired)){
            logLineUSB("ERROR stop active operations or check storage");return;
        }
        logLineUSB("LAN saved, restarting");return;
    }
#endif
#if RANGE_N16R8
    if(fleet::wifi&&!strcmp(line,"wifi setup")){logLineUSB("Use link espnow first");return;}
#endif
    if(master&&(!strcmp(line,"wifi setup")||!strcmp(line,"wifi finish"))){
        if(!updating()&&!probing&&!stationBusy()&&!tunnelActive&&encrypted&&
           prefs.putBool("setup",!strcmp(line,"wifi setup"))==1){
            logLineUSB("SETUP restarting");delay(120);ESP.restart();
        }
        logLineUSB("RP ERROR");return;
    }
    if(!strncmp(line,"wifi ",5)){
        logLineUSB(stationQueue(line+5)?"RP OK":"RP ERROR");
        wan::wipe(line,strlen(line));return;
    }
    char *cmd=strtok(line," \t");
    if (!cmd) return;
    if(!strcmp(cmd,"gp")){
        logLineUSB(corrections::gpsQueue(strtok(nullptr,"\n"))?"RP OK":"RP ERROR");return;
    }
    char *arg=strtok(nullptr," \t");
    char *arg2=strtok(nullptr," \t");
    // The N16R8 base shares the same snapshot and command queue as the rover.
    // A serial session does not require the home HTTPS listener or a tunnel.
    bool dashboard=!master;
#if RANGE_N16R8
    dashboard=dashboard||(jobs&&live&&book&&!setupAP);
#endif
    if(dashboard&&!strcmp(cmd,"rpstate")){getState(nullptr);return;}
    if(dashboard&&!strcmp(cmd,"rpcsv")){if(runUntil||updating()||tunnelActive)logLineUSB("RP ERROR");else download(nullptr);return;}
    if(dashboard&&!strcmp(cmd,"rpcmd")){
        char data[64];char* tail=strtok(nullptr,"\n");
        snprintf(data,sizeof(data),"%s %s %s",arg?arg:"",arg2?arg2:"",tail?tail:"");
        logLineUSB(queueJob(data)?"RP OK":"RP ERROR");return;
    }
    if (!strcmp(cmd,"status")) {status(); return;}
    if(!strcmp(cmd,"rtk")){rtkCommand(arg,arg2,strtok(nullptr," \t"));return;}
#if RANGE_USB_NCM
    if(master&&!strcmp(cmd,"homeweb")){
        logLineUSB(homeConsole::enable(arg)?"HOME saved":"HOME check uplink or use homeweb on|off");
        return;
    }
#endif
    if(!strcmp(cmd,"relay")){
        if(!arg||!arg2||strcmp(arg,"confirm")||probing||directProbe||stationBusy()||setupAP||
           !startRadioCopy(arg2))logLineUSB("PROBE failed=check_signed_image_link_and_idle_state done=failed");
        return;
    }
    if(!strcmp(cmd,"probe")){probeCommand(arg,arg2);return;}
    if(probing||directProbe){logLineUSB("ERROR wait for probe");return;}
    if (!strcmp(cmd,"help") || !strcmp(cmd,"?")) {help();return;}
    if (!strcmp(cmd,"led")) {pulse(3000);logLineUSB("LED test 3s");return;}
    if (!strcmp(cmd,"resetstats")) {attempts=successes=0;status();return;}
#if RANGE_N16R8
    if(!strcmp(cmd,"tunnel")&&arg&&!arg2){
        const char* options[]={"off","on","disable","enable","pause","resume"};
        for(unsigned i=0;i<6;i++)if(!strcmp(arg,options[i])){routeCommand(i);status();return;}
    }
#endif
    if(!strcmp(cmd,"tunnel")&&arg&&(!strcmp(arg,"on")||!strcmp(arg,"off"))){
        setTunnelRequest(!strcmp(arg,"on"));return;
    }
    if(!strcmp(cmd,"uplink")){
        if(!arg)stationQueue("pause");
        else if(arg2){
            char value[212];snprintf(value,sizeof(value),"join %u %s %s",CHANNEL,arg,arg2);
            logLineUSB(stationQueue(value)?"RP OK":"RP ERROR");
            wan::wipe(value,sizeof(value));
        }
        return;
    }
    if(stationBusy()){logLineUSB("ERROR wait for Wi-Fi");return;}
    if(updating()||isSecurity(alternate)||switching||tunnelActive){
        logLineUSB("ERROR link change in progress");return;
    }
    if(!strcmp(cmd,"hotspot") && arg && (!strcmp(arg,"on")||!strcmp(arg,"off")) && (!arg2||!strcmp(arg2,"save"))){
        bool on=!strcmp(arg,"on"),save=arg2!=nullptr;
        if(master){
            Event reply;
            bool ok=exchange(frame(AP_SET,esp_random(),0,on|(save<<1)),AP_REPLY,reply,350);
            logLineUSB(ok?"HOTSPOT request received by rover":"ERROR no rover reply for hotspot");
        }else scheduleAP(on,save);
        return;
    }
    if(!master && !strcmp(cmd,"statusap")){logfUSB("HOTSPOT active=%d saved=%d clients=%d\\n",hotspot,savedAP,apFlags()>>2);return;}
    if (!master) {help(); return;}
    if(!strcmp(cmd,"brightness")){
        char* end=nullptr;
        double pct=arg?strtod(arg,&end):-1;
        if(!arg||arg2||!end||end==arg||*end||!(pct>=0&&pct<=100)){
            logLineUSB("ERROR brightness 0..100 percent");return;
        }
        if(!saveBrightness(lround(pct*10))){logLineUSB("ERROR LED save failed");return;}
        logfUSB("LED saved %.1f%% duty=%u/1024. Rover follows on next ping.\n",brightness/10.,ledDuty());
        nextPing=millis();status();return;
    }
    if(!strcmp(cmd,"encryption")){
        if(!arg||!arg2||strcmp(arg2,"confirm")||(strcmp(arg,"on")&&strcmp(arg,"off"))||strtok(nullptr," \t")){
            logLineUSB("ERROR use encryption on|off confirm");return;
        }
        switchPair(!strcmp(arg,"on")?ENC_ON:ENC_OFF);return;
    }
    if(!strcmp(cmd,"channel") && arg){
        char *end;long n=strtol(arg,&end,10);
        if(*end||n<1||n>11||!arg2||(strcmp(arg2,"confirm")&&strcmp(arg2,"testrollback"))){
            logLineUSB("ERROR use channel 1..11 confirm");return;
        }
        switchPair(n,!strcmp(arg2,"testrollback"));return;
    }
    if(!strcmp(cmd,"webcheck")&&!stationBusy()&&!uplink&&!setupAP&&!verifyAt){
        directProbe=true;checkWeb(arg);directProbe=false;return;
    }
    if(!strcmp(cmd,"mode")||!strcmp(cmd,"power")||!strcmp(cmd,"interval")||!strcmp(cmd,"defaults"))trial=false;
    if (!strcmp(cmd,"lights")) {
        pulse(3000);
        Event e{};
        bool heard=exchange(frame(LIGHT,bootId,seq),LIT,e,350);
        logfUSB("LIGHTS master=%lu/1024 rover=%ld/1024 reply=%u duration=3s\n",ledcRead(ledPin),heard?long(e.h.count):-1L,heard);
        return;
    }
    if (!strcmp(cmd,"interval") && arg) {
        char *end;
        long x=strtol(arg,&end,10);
        if (*end || arg2 || x<250 || x>2000) {logLineUSB("ERROR interval 250..2000 ms");return;}
        intervalMs=x;
        nextPing=millis();
        status(); return;
    }
    if (!strcmp(cmd,"test")) {
        auto number=[](char *s,int def) -> long {
            if (!s) return def;
            char *end;
            long n=strtol(s,&end,10);
            return *end ? 0 : n;
        };
        long seconds=number(arg,10),size=number(arg2,MAX_DATA);
        char *setting=strtok(nullptr," \t");
        long rate=0;
        if(setting){
            rate=!strcmp(setting,"max")?-1:!strcmp(setting,"auto")?0:number(setting,0);
            if(measuredMode()!=5||((rate<10||rate>10000)&&strcmp(setting,"auto")&&strcmp(setting,"max"))){
                logLineUSB("ERROR direct Wi-Fi only: test seconds bytes [auto|max|10..10000 kbps]");return;
            }
        }
        if (seconds<1 || seconds>60 || size<1 || size>MAX_DATA || strtok(nullptr," \t")) {
            logLineUSB("ERROR test [1..60 seconds] [1..230 bytes]"); return;
        }
        benchmark(seconds,size,rate);return;
    }
    if (!strcmp(cmd,"save")) {
        bool ok=persistRadio();
        logLineUSB(ok?"Saved on master":"ERROR could not save");
        return;
    }
    uint8_t m=mode,p=powerIdx;
    if (!strcmp(cmd,"defaults")) {m=0;p=1;intervalMs=1000;}
    else if (!strcmp(cmd,"mode") && arg) {
        m=0;
        while (m<std::size(modes) && strcmp(arg,modes[m].name)) m++;
    } else if (!strcmp(cmd,"power") && arg) {
        p=0;
        while (p<std::size(powers) && strcmp(arg,powers[p].name)) p++;
    } else {help();return;}
    if (!valid(m,p) || arg2) {help();return;}
    uint8_t oldMode=mode,oldPower=powerIdx;
    if (!configure(m,p)) {configure(oldMode,oldPower);return;}
    attempts=successes=0; nextPing=millis();
    status();
}
bool startBaseSetup(){
    IPAddress ip(192,168,5,1);
    if(!WiFi.enableAP(true)||!WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0))||
       !WiFi.softAP("RangePair-Base",accessConfig.wifi,CHANNEL,0,2,false,WIFI_AUTH_WPA2_PSK))return false;
    esp_wifi_set_protocol(WIFI_IF_AP,BGN);
    esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
    configure(mode,powerIdx);
    httpd_uri_t routes[]={
        {"/layout.css",HTTP_GET,stylesheet,nullptr},{"/",HTTP_GET,correctionPage,nullptr},{"/rtk",HTTP_GET,correctionPage,nullptr},
        {"/rtk/state",HTTP_GET,correctionGet,nullptr},{"/rtk",HTTP_POST,correctionPost,nullptr}};
    return management::start(&server,routes,true);
}
void serviceButton(){
    static BootHold hold;
    static uint32_t flash=0;
    const bool busy=updating()||verifyAt||probing||directProbe||switching||runUntil;
    auto action=hold.sample(!digitalRead(bootPin),busy,millis());
    if(action==BootHold::Armed)logLineUSB("RESET armed. Release BOOT to restore this board.");
    if(hold.armed&&due(flash)){pulse(100);flash=millis()+220;}
    if(action==BootHold::Reset){
        if(!prefs.clear()||(RANGE_USB_NCM&&!prefs.putBool("wired",false))||(master&&!prefs.putBool("setup",true))){
            logLineUSB("RESET storage error");return;
        }
        logLineUSB("RESET defaults restored");delay(100);ESP.restart();
        return;
    }
    if(action==BootHold::Short){
        if(!master&&!tunnelActive&&!usbLan){scheduleAP(!hotspot,true);pulse(500);}
        if(master&&setupAP)setupJob=-1;
    }
    if(!master||!setupAP||busy||stationBusy()||hold.down)return;
    const int job=setupJob.exchange(0);
    if(!job)return;
    bool ok=job==-1?prefs.putBool("setup",false)==1:
        (!uplink&&channelValid(job)&&prefs.putUShort("linkch",job)==2);
    if(ok){delay(450);ESP.restart();}
}
struct ConsoleInput {char line[240]{};unsigned used=0;};
void console(Stream& input,ConsoleInput& state) {
    auto& line=state.line;
    auto& used=state.used;
    while(input.available()&&!usbBridge) {
        int c=input.read();
        if (c=='\n' || c=='\r') {
            if (used && used<sizeof(line)) {line[used]=0;command(line);}
            wan::wipe(line,sizeof(line));used=0;
        } else if (c>=32 && c<127 && used<sizeof(line)) line[used++]=tolower(c);
    }
}
} // namespace

void setup() {
    Serial.setRxBufferSize(4096);
    Serial.setTxBufferSize(6656);
    Serial.begin(115200);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_STA,mac));
    master=!memcmp(mac,MASTER,6);
    if (!master && memcmp(mac,ROVER,6)) {
        while(true) {logLineUSB("Unpaired board. Check MACs in source."); delay(3000);}
    }
#if RANGE_N16R8
    // Role marker is part of the provisioned image and survives NVS reset.
    if(!strncmp(SSID,"RangePair-R",11)&&SSID[11]>='2'&&SSID[11]<='4'&&SSID[12]=='-'){
        if(master){while(true){logLineUSB("Use the primary image on the base");delay(3000);}}
        roverNet=SSID[11]-'0'+4;
    }
#endif
    peer=master?ROVER:MASTER;
    role=master?"MASTER":"ROVER";
    bool storage=prefs.begin("rangepair",false);
    loadAccess(storage);
    if(storage)lights::load();
    ESP_ERROR_CHECK(ledcAttach(ledPin,PWM_HZ,PWM_BITS)?ESP_OK:ESP_FAIL);
    ledcWrite(ledPin,0);
    lights::begin();
    if(storage){
        uint16_t value=prefs.getUShort("lamp",50);
        if(value<=1000)brightness=value;
        localLamp=!master&&prefs.getBool("lampLocal",false);
    }
    uint16_t ch=storage?prefs.getUShort("linkch",6):6;
    if(channelValid(ch&255))CHANNEL=ch&255;
    if(master&&channelValid(ch>>8)){alternate=ch>>8;recoverAt=millis()+2600;}
    inbox=xQueueCreate(master?64:32,sizeof(Event));
    done=xQueueCreate(1,sizeof(Sent));
    ESP_ERROR_CHECK(esp_wifi_set_protocol(WIFI_IF_STA,WIFI_PROTOCOL_11B|WIFI_PROTOCOL_11G|WIFI_PROTOCOL_11N|WIFI_PROTOCOL_LR));
    ESP_ERROR_CHECK(esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE));
    ESP_ERROR_CHECK(esp_now_init());
    esp_now_peer_info_t other{};
    memcpy(other.peer_addr,peer,6);
    ESP_ERROR_CHECK(esp_now_set_pmk(PMK));
    uint16_t security=storage?prefs.getUShort("pairenc",ENC_ON):ENC_ON;
    encrypted=(security&255)!=ENC_OFF;
    if(master&&isSecurity(security>>8)){alternate=security>>8;recoverAt=millis()+2600;}
    other.encrypt=encrypted;
    if(encrypted)memcpy(other.lmk,LMK,sizeof(LMK));
    other.channel=0;
    other.ifidx=WIFI_IF_STA;
    ESP_ERROR_CHECK(esp_now_add_peer(&other));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(received));
    ESP_ERROR_CHECK(esp_now_register_send_cb(sent));
    bootId=esp_random();

#if RANGE_N16R8
    if(master&&storage)savedRoute=prefs.getBool("routeAuto",false);
#endif
    if (master && storage) {
        uint16_t saved=prefs.getUShort("radio",1);
        if (valid(saved>>8,saved&255)) {mode=saved>>8;powerIdx=saved&255;}
        uint16_t savedMs=prefs.getUShort("interval",1000);
        if (savedMs>=250 && savedMs<=2000) intervalMs=savedMs;
    }
    if (!configure(mode,powerIdx)) ESP_ERROR_CHECK(configure(0,1)?ESP_OK:ESP_FAIL);
    pinMode(bootPin,INPUT_PULLUP);
    if(!checkButtonTiming()){logLineUSB("BOOT timing self-test failed");abort();}
    setupAP=master&&storage&&prefs.getBool("setup",false);
#if RANGE_N16R8
    management::plainWanted=!setupAP&&storage&&prefs.getBool("httpWeb",false);
#endif
#if RANGE_USB_NCM
    UsbLan::prepare();
    if(!setupAP && storage && prefs.getBool("wired",false)){
        usbLan=UsbLan::begin(master,mac);
        if(!usbLan)logLineUSB("ERROR USB Ethernet failed, using Wi-Fi");
    }else if(!UsbLan::serialOnly(master))logLineUSB("ERROR native USB serial startup");
#endif
    wan::begin();rtkBegin();
#if RANGE_N16R8
    fleet::begin();
#endif
    if(setupAP&&!startBaseSetup()){
        management::stop(&server);
        WiFi.enableAP(false);setupAP=false;logLineUSB("SETUP hotspot failed");
    }
    if(!master
#if RANGE_N16R8
       ||buffers::expanded
#endif
    ){
        lockData=xSemaphoreCreateMutex();jobs=xQueueCreate(5,sizeof(Job));
#if RANGE_N16R8
        void* logMemory=buffers::expanded?ps_malloc(sizeof(Log)):nullptr;
        book=logMemory?new(logMemory) Log{}:new Log{};
#else
        book=new Log{};
#endif
        live=new View{};
    }
    if(!master){
        savedAP=storage?prefs.getBool("ap",true):true;
        if(usbLan){
            if(!startHttp())logLineUSB("ERROR USB dashboard startup");
        }else if(savedAP||(RANGE_USB_NCM&&prefs.getBool("wired",false)))setHotspot(true,false);
    }
#if RANGE_N16R8
    fleet::restoreWifi();
#endif
    initBootCheck();status();help();
    for(int i=0;i<(master?1:2);i++) {
        pulse(130);delay(150);tickLed();delay(140);
    }
    nextPing=millis()+400;
}
void loop() {
    redirector::tick();
    tickLed();
    if(directProbe&&!probing){
        directProbe=false;esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
        esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);WiFi.setSleep(false);configure(mode,powerIdx);
    }
    serviceButton();
    if(lanRestart&&due(lanRestart)&&!updating()&&!probing)ESP.restart();
    if(!usbBridge){
        static ConsoleInput uart;
        if(Serial.available())uartSeenAt=millis();
        console(Serial,uart);
#if RANGE_USB_NCM
        static ConsoleInput native;
        console(UsbLan::serial,native);
#endif
    }
    bootCheck();otaTick();wan::tick();rtkTick();
#if RANGE_N16R8
    fleet::tick();caster::tick();
    // Rebind only dashboard listeners after the authenticated POST has
    // replied. The radio, IP tunnel and in-memory walk stay up.
    static uint32_t rebind=0;
    if(httpChange&&!updating()&&!setupAP&&!runUntil){
        if(!rebind)rebind=millis()+600;
        else if(due(rebind)){
            bool enabled=httpChange.exchange(0)>0;
            rebind=0;
            if(prefs.putBool("httpWeb",enabled)==1){
                management::plainWanted=enabled;
                if(server){
                    management::stop(&server);
                    if(!master&&!startHttp())logLineUSB("Dashboard restart failed");
                }
            }else logLineUSB("HTTP setting not saved");
        }
    }
#endif
    if(!directProbe)tunnelTick();
#if RANGE_USB_NCM
    if(master&&!setupAP)homeConsole::tick();
#endif
    if (master) {
        Event req;
        if(nextEvent(req,0)&&!directProbe){
            if(!probing&&req.h.kind>=FW_BEGIN&&req.h.kind<=FW_STATUS)incomingOTA(req);
            else if(req.h.kind==IP_REQUEST)tunnelControl(req.h);
            else if(!probing&&!updating()&&(!tunnelActive||req.h.kind==LED_REQ||req.h.kind==REMOTE_SET))remote(req.h);
        }
        resolveChannel();
        if (!directProbe&&!broadScan()&&!updating()&&!isSecurity(alternate)&&due(nextPing)) heartbeat();
        if(updating()&&due(nextPing)){logfUSB("UPDATE active %u%%\n",otaProgress());nextPing=millis()+1500;}
        delay(1);
    } else {
        Event e;
        if (nextEvent(e,pdMS_TO_TICKS(tunnelActive?1:5))) receiveRover(e);
#if RANGE_N16R8
        // Drain short Wi-Fi bursts without waiting another tick or
        // starving control, USB and the dashboard on a sustained stream.
        for(int i=1;i<8&&fleet::wifi&&runUntil;i++){
            if(!nextEvent(e,0))break;
            receiveRover(e);
        }
#endif
        channelTick();
        if(!sw.id&&!updating())roverService();else refreshView();
    }
}





// ESP-IDF normally pins a local reply to its source interface, even if
// the default route is the radio. Forwarded HTTPS connections from the
// home subnet must also reply through the radio to reverse the base NAT.
extern "C" struct netif* __real_ip4_route_src_hook(const ip4_addr_t*,const ip4_addr_t*);
extern "C" struct netif* __wrap_ip4_route_src_hook(const ip4_addr_t* src,const ip4_addr_t* dst){
#if RANGE_N16R8
    // An unwired base shares its .5 LAN with the radio AP. The outer
    // Wi-Fi socket uses the station netif. Inner .5 traffic uses the tunnel.
    if(!master&&fleet::wifi&&fleet::ticket.network==5&&dst&&ntohl(dst->addr)==0xc0a80501u&&
       (!src||!src->addr||src->addr==fleet::linkAddr(fleet::own()))){
        for(auto* p=netif_list;p;p=p->next)
            if(p!=&air&&netif_is_up(p)&&netif_ip4_addr(p)->addr==fleet::linkAddr(fleet::own()))return p;
    }
    if(master&&tunnelActive&&dst&&fieldNet(ntohl(dst->addr)>>8)){
        auto* n=fleet::interfaceFor(ip4_addr3(dst));
        if(n&&netif_is_up(n))return n;
    }
    if(!master&&roverNet!=4&&tunnelActive&&src&&dst&&ip4_addr3(src)==roverNet&&
        ip4_addr1(src)==192&&ip4_addr2(src)==168&&ip4_addr4(src)==1&&
        (ntohl(dst->addr)>>8)!=(0xc0a800u+roverNet)&&netif_is_up(&air)&&
        forwards::viaRadio(false,shared,ip4_addr1(dst),ip4_addr2(dst),ip4_addr3(dst),ip4_addr4(dst)))return &air;
#endif
    if(tunnelActive && src && dst &&
        ip4_addr1(src)==192 && ip4_addr2(src)==168 && ip4_addr3(src)==(master?5:4) && ip4_addr4(src)==1 &&
        netif_is_up(&air)&&forwards::viaRadio(master,shared,ip4_addr1(dst),ip4_addr2(dst),ip4_addr3(dst),ip4_addr4(dst)))
        return &air;
    return __real_ip4_route_src_hook(src,dst);
}

// Keep the two field LANs routed even when the base shares home Wi-Fi.
// In particular, do not source-NAT a rover reply to a base laptop.
extern "C" err_t __real_ip_napt_forward(pbuf*,ip_hdr*,netif*,netif*);
extern "C" err_t __wrap_ip_napt_forward(pbuf* p,ip_hdr* h,netif* in,netif* out){
    if(master&&(in==&air
#if RANGE_N16R8
        ||(in&&in->name[0]=='r'&&in->name[1]=='x')
#endif
    )&&fromLan(reinterpret_cast<const uint8_t*>(&h->dest),5))return ERR_OK;
    return __real_ip_napt_forward(p,h,in,out);
}
// ESP lwIP looks up inbound maps by protocol and port. Limit these entries
// to the station address and directly attached uplink subnet. Ordinary
// replies to outbound NAT connections may come from any remote address.
extern "C" void __real_ip_napt_recv(pbuf*,ip_hdr*);
extern "C" void __wrap_ip_napt_recv(pbuf* p,ip_hdr* h){
#if RANGE_N16R8
    if(master&&fleet::mask&&h->dest.addr!=mapIP)return;
    if(master&&fleet::mask&&!forwards::local(h->src.addr,mapIP,mapMask)&&IPH_PROTO(h)==6){
        uint16_t dst;
        if(pbuf_copy_partial(p,&dst,2,IPH_HL(h)*4+2)!=2)return;
        for(auto port:fleet::registry.port)if(port&&port==ntohs(dst))return;
    }
#endif
    if(master&&forwardMask&&h->dest.addr!=mapIP)return;
    if(master&&forwardMask&&!forwards::local(h->src.addr,mapIP,mapMask)&&
       (IPH_PROTO(h)==6||IPH_PROTO(h)==17)){
        uint16_t port;
        if(pbuf_copy_partial(p,&port,2,IPH_HL(h)*4+2)!=2)return;
        for(const auto& f:installed.list)if(f.transport()==IPH_PROTO(h)&&f.outside==ntohs(port))return;
    }
    __real_ip_napt_recv(p,h);
}
