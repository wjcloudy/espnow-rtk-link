// Exercise group control with synthetic peers. The cryptographic API below is a
// fail-closed stub so this host test cannot accidentally treat clear data as RTCM.
#include <cstdint>
#include <cstring>
#include <cassert>
constexpr int extra=3,RT_SIM=1,RT_CORRECTION=2,GROUP_KEY=3,GROUP_READY=4;
bool master=true,encrypted=true,wifi=false,switching=false,trial=false,runUntil=false;
uint32_t mask=1,bootId=100,lastId=0;
bool used(unsigned i){return mask&(1u<<i);}
bool updating(){return false;}
bool broadScan(){return false;}
unsigned millis(){return 42;}
bool due(uint32_t t){return millis()>=t;}
struct Header {int kind;uint32_t id,seq,count;};
Header frame(int kind,uint32_t id,uint32_t seq,uint32_t count){return {kind,id,seq,count};}
struct Event {Header h;int slot;unsigned length;uint8_t tag[230];};
struct Packet {Header h;uint8_t bytes[230];};
struct Peer {uint32_t boot;bool online;bool ready(){return online;}}list[extra]={{202,true},{303,true},{404,false}};
namespace corrections {uint32_t remoteBoot=101;bool ready(){return true;}}
namespace lights {void received(){assert(false);}}
void correctionEvent(Event&){assert(false);}
constexpr uint8_t all[6]={255,255,255,255,255,255};
int offers=0;
bool sendFrame(Header h,unsigned n=0,const void* bytes=nullptr,int slot=0){
    assert(h.kind==GROUP_KEY&&slot==offers&&h.id==bootId&&h.count==(slot?202u:101u)&&n==32&&bytes);
    offers++;return true;
}
bool sendNow(const uint8_t*,const uint8_t*,unsigned){assert(false);return false;}
void esp_fill_random(void* p,size_t n){memset(p,1,n);}
int esp_random(){return 24;}
constexpr int WIFI_IF_STA=1,ESP_OK=0,MBEDTLS_CIPHER_ID_AES=1,MBEDTLS_GCM_ENCRYPT=1;
struct esp_now_peer_info_t {uint8_t peer_addr[6];int ifidx;};
int esp_now_add_peer(esp_now_peer_info_t*){return ESP_OK;}
struct {bool getBool(const char*,bool value){return value;}}prefs;
struct mbedtls_gcm_context{};
void mbedtls_gcm_init(mbedtls_gcm_context*){}
void mbedtls_gcm_free(mbedtls_gcm_context*){}
int mbedtls_gcm_setkey(...){return -1;}
int mbedtls_gcm_crypt_and_tag(...){return -1;}
int mbedtls_gcm_auth_decrypt(...){return -1;}
#include "../src/group_rtcm.h"
int main(){
    initGroup();groupReady=true;
    assert(!groupActive());offerGroup();offerGroup();assert(offers==2);
    Event a{frame(GROUP_READY,101,groupId,bootId),0,0,{}};
    Event b{frame(GROUP_READY,202,groupId,bootId),1,0,{}};
    groupControl(a);assert(!groupActive());
    b.h.seq++;groupControl(b);assert(!groupActive());
    b.h.seq--;groupControl(b);assert(groupActive());
    list[0].boot++;assert(!groupActive());groupControl(b);assert(!groupActive());
    b.h.id++;groupControl(b);assert(groupActive());
    wifi=true;assert(!groupActive());wifi=false;
    mask=3;assert(!groupActive());
    list[1].online=false;assert(groupActive());
    list[0].online=false;assert(!groupActive());
    list[0].online=true;encrypted=false;assert(!groupActive());
    encrypted=true;oneCopy=false;assert(!groupActive());
    oneCopy=true;groupReady=false;assert(!groupActive());
    groupReady=true;rotateGroup();assert(!groupActive());
    assert(!groupSend(frame(RT_CORRECTION,1,2,3),3,all));
}
