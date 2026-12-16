// Drive the firmware scheduler with a deterministic radio and clock.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using String=std::string;
using QueueHandle_t=int;
using wifi_auth_mode_t=int;
enum {WIFI_AUTH_WPA_PSK=1,WIFI_AUTH_WPA2_PSK,WIFI_AUTH_WPA_WPA2_PSK,
      WIFI_AUTH_WPA3_PSK,WIFI_AUTH_WPA2_WPA3_PSK,WIFI_SECOND_CHAN_NONE,
      WIFI_IF_STA,BGN,WIFI_PROTOCOL_LR,WL_CONNECTED,WAN_REQUEST,WAN_REPORT};
constexpr int WIFI_SCAN_FAILED=-2,WIFI_SCAN_RUNNING=-1;
constexpr char SSID[]="test-rover";
struct IPAddress {
    uint32_t value;
    IPAddress(uint32_t v):value(v){}
    IPAddress(unsigned a,unsigned b,unsigned c,unsigned d):value(a|(b<<8)|(c<<16)|(d<<24)){}
    operator uint32_t() const{return value;}
    String toString()const{return "";}
};
unsigned CHANNEL=6,mode=0,powerIdx=0,bootId=1,lastId=2;
bool master=true,encrypted=true,uplink=false,setupAP=false,switching=false;
bool trial=false,alternate=false,probing=false,directProbe=false,runUntil=false,verifyAt=false;
bool tunnelActive=false,requestTunnel=false,shared=false,peer=true;
uint32_t now=500;
uint32_t millis(){return now;}
bool due(uint32_t deadline){return int32_t(now-deadline)>=0;}
void setTunnelRequest(bool on){requestTunnel=true;tunnelActive=on;}
void switchPair(unsigned ch){if(peer)CHANNEL=ch;}
void logLineUSB(const char*){}
bool channelValid(unsigned ch){return ch>=1&&ch<=11;}
bool updating(){return false;}
void esp_wifi_set_channel(int,int){}
void esp_wifi_set_protocol(int,int){}
void esp_wifi_scan_stop(){}
void configure(int,int){}
uint32_t esp_random(){return 11;}
#define strlcpy testCopy
void testCopy(char* dest,const char* src,size_t n){snprintf(dest,n,"%s",src);}
struct Event {struct {unsigned kind,id,count,seq;} h;unsigned length;uint8_t tag[230];};
int frame(unsigned,unsigned,unsigned=0,unsigned=0){return 0;}
void sendFrame(int,size_t,const void*){}
int xQueueCreate(int,size_t){return 1;}
int xQueueReceive(int,void*,int){return 0;}
int xQueueSend(int,void*,int){return 1;}
#define configASSERT assert
struct Storage {
    bool isKey(const char*){return false;}
    bool remove(const char*){return true;}
    size_t getBytesLength(const char*){return 0;}
    void getBytes(const char*,void*,size_t){}
    size_t putBytes(const char*,const void*,size_t n){return n;}
} prefs;
struct Radio {
    unsigned ap=11,filter=0;
    bool connected=false,correct=true;
    uint8_t mac[6]{};
    void setAutoReconnect(bool){}
    void setSleep(bool){}
    void scanDelete(){}
    int scanNetworks(bool,bool,bool,int,unsigned ch){filter=ch;return WIFI_SCAN_RUNNING;}
    int scanComplete(){return filter==0||filter==ap?1:0;}
    int encryptionType(int){return WIFI_AUTH_WPA2_PSK;}
    const uint8_t* BSSID(int){return mac;}
    String SSID(int=0){return "test";}
    int RSSI(int=0){return -55;}
    unsigned channel(int=0){return ap;}
    void begin(const char*,const char*,unsigned ch,uint8_t*){assert(ch==ap&&CHANNEL==ap);connected=correct;}
    int status(){return connected?WL_CONNECTED:0;}
    IPAddress localIP(){return IPAddress(192,168,1,22);}
    IPAddress subnetMask(){return IPAddress(255,255,255,0);}
    void disconnect(bool,bool){connected=false;}
} WiFi;
uint8_t forwardMask=0;
struct {unsigned generation;} accessConfig{};
#include "../src/uplink.h"

int main(){
    using forwards::viaRadio;
    assert(viaRadio(false,true,192,168,10,24));
    assert(!viaRadio(false,false,192,168,10,24));
    assert(!viaRadio(true,true,192,168,10,24));
    assert(viaRadio(true,false,192,168,4,1)&&viaRadio(false,false,192,168,5,1));
    assert(!viaRadio(false,true,192,168,4,2)&&!viaRadio(false,true,192,168,4,255));
    assert(!viaRadio(false,true,255,255,255,255)&&!viaRadio(false,true,224,0,0,1));
    using namespace wan;
    begin();
    Request rule{Forward,{},0};
    auto parseRule=[&](const char* line){return forwards::parse(line,rule.channel,rule.profile.rules.list[0]);};
    assert(!parseRule("1 6 5090 5 80")&&!parseRule("5 6 8080 4 80"));
    assert(!parseRule("1 6 65538 3 80")&&!parseRule("1 6 1024 254 80"));
    assert(!parseRule("1 6 1024 1 80")&&parseRule("1 6 1024 1 443"));
    assert(!parseRule("1 17 8080 5 70000")&&!parseRule("1 17 8080 5 80x"));
    assert(!parseRule("1 6 8080 -1 80")&&!parseRule("1 17 65535 9 90"));
    assert(parseRule("1 6 8080 20 80")&&validRequest(rule));
    apply(rule);assert(info.result==Missing);
    assert(forwards::local(0x0a000003,0x0a000002,0xffffff00));
    assert(!forwards::local(0x0a000103,0x0a000002,0xffffff00));
    assert(!forwards::local(0x0a000003,0x0a000002,0));
    apply({Scan,{},0});
    assert(broadScan());
    serviceStation();
    assert(!broadScan()&&info.rows==1);
    Request join{Join,{"test","test-only",1,{}},11};
    apply(join);
    assert(broadScan());
    serviceStation();
    assert(CHANNEL==6&&!broadScan());
    serviceStation();serviceStation();
    assert(CHANNEL==11&&uplink&&saved.enabled);
    assert(!saved.rules.list[0].proto);
    apply(rule);assert(info.result==Ok&&saved.rules.list[0].outside==8080);
    assert(parseRule("2 6 8080 21 80"));apply(rule);assert(info.result==Failed);
    assert(parseRule("2 6 8081 20 80"));apply(rule);assert(info.result==Failed);
    assert(parseRule("2 17 8080 20 80"));apply(rule);assert(info.result==Ok);
    assert(parseRule("2 0 0 0 0"));tunnelActive=true;apply(rule);assert(info.result==Busy);
    tunnelActive=false;apply(rule);assert(info.result==Ok&&!saved.rules.list[1].proto);
    // AP moves while the tunnel is in use. Wait for the peer to stop it.
    WiFi.ap=1;serviceStation();now+=65000;serviceStation();
    assert(!uplink&&phase==Finding);
    serviceStation();assert(broadScan());
    tunnelActive=true;serviceStation();serviceStation();
    assert(requestTunnel&&!tunnelActive&&CHANNEL==11);
    requestTunnel=false;serviceStation();serviceStation();serviceStation();
    assert(CHANNEL==1&&uplink&&tunnelActive);
    tunnelActive=requestTunnel=false;
    // A bad replacement leaves the previous credentials and channel intact.
    WiFi.ap=11;WiFi.correct=false;
    strcpy(join.profile.password,"bad-password");
    apply(join);serviceStation();serviceStation();
    assert(CHANNEL==11&&!uplink);
    now+=12000;serviceStation();serviceStation();
    assert(CHANNEL==1&&!strcmp(saved.password,"test-only"));
    // No peer agreement prevents association on another channel.
    peer=false;WiFi.correct=true;
    apply(join);serviceStation();serviceStation();
    assert(CHANNEL==1&&!WiFi.connected&&info.result==WrongChannel);
    apply({Pause,{},0});now+=120000;serviceStation();
    assert(!saved.enabled&&phase==None&&saved.rules.list[0].outside==8080);
    apply({Forget,{},0});assert(!saved.rules.list[0].proto);
}
