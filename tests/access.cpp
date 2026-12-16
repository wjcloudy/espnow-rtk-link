// Exercise the actual password handler with a split HTTP body and simulated NVS.
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_FAIL=-1,HTTPD_400_BAD_REQUEST=400;
struct httpd_req_t {size_t content_len;const char *body;bool header;};
int httpd_req_recv(httpd_req_t* r,char *out,size_t n){
    n=std::min<size_t>(3,n);memcpy(out,r->body,n);r->body+=n;return n;
}
int httpd_req_get_hdr_value_str(httpd_req_t* r,const char*,char *out,size_t){
    strcpy(out,"1");return r->header?ESP_OK:ESP_FAIL;
}
void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
void httpd_resp_set_type(httpd_req_t*,const char*){}
int httpd_resp_send(httpd_req_t*,const char*,size_t){return ESP_OK;}
int httpd_resp_sendstr(httpd_req_t*,const char*){return ESP_OK;}
void httpd_resp_send_err(httpd_req_t*,int,const char*){}
#define strlcpy(dst,src,n) std::strncpy(dst,src,n)
#define mbedtls_ct_memcmp memcmp
const char *PASS="RangePair-Setup";
const char dashAuth[]="previous-login";
const uint8_t passwordPage[]={0},authKey[]={0};
bool master=false,tunnelActive=false,runUntil=false;
struct Log{bool running;} logData{},*book=&logData;
bool updating(){return false;}
bool pendingBoot(){return false;}
uint32_t millis(){return 0;}
uint32_t esp_random(){static uint32_t n=0;return n+=2;}
namespace management {
    bool initial=false;
    uint8_t expected[32];
    void machineKey(const uint8_t*){}
    void digest(const char *s,uint8_t *out){
        memset(out,0,32);
        for(size_t i=0;s[i];i++)out[i%32]^=s[i];
    }
    void password(const char *s,uint8_t *out){digest(s,out);}
}
struct Memory {
    std::string data;
    bool fail=false;
    size_t getBytesLength(const char*){return data.size();}
    size_t getBytes(const char*,void* dst,size_t n){memcpy(dst,data.data(),n);return n;}
    size_t putBytes(const char*,void* src,size_t n){
        if(fail)return 0;
        data.assign((char*)src,n);return n;
    }
} prefs;
#include "../src/access.h"
bool save(std::string text,bool header=true){
    httpd_req_t req{text.size(),text.c_str(),header};
    return saveAccess(&req)==ESP_OK;
}
int main(){
    loadAccess(true);
    assert(management::initial);
    std::string pair="new web password\nnew Wi-Fi password";
    assert(!save(pair,false)&&!save("\nnew Wi-Fi password")&&!save("new web password\n"));
    assert(!save("RangePair-Admin\nnew Wi-Fi password")&&!save("new web password\nRangePair-Setup"));
    assert(!save("same-login\nsame-login")&&!save("short\nnew Wi-Fi password"));
    assert(!save(std::string(64,'A')+"\nnew Wi-Fi password"));
    assert(!save(pair+std::string(1,'\0'))&&!save(pair+"\n"));
    tunnelActive=true; // First login can come through the base over ESP-NOW.
    prefs.fail=true;assert(!save(pair)&&management::initial&&!accessPending);prefs.fail=false;
    assert(save(pair)&&accessPending&&!management::initial);tunnelActive=false;
    assert(!save(pair));
    accessPending=false;loadAccess(true);
    assert(!strcmp(accessConfig.wifi,"new Wi-Fi password"));
    auto previous=accessConfig;
    assert(!save("new Wi-Fi password\n")&&save("\nchanged Wi-Fi"));
    accessPending=false;loadAccess(true);
    assert(!memcmp(previous.web,accessConfig.web,32)&&previous.generation!=accessConfig.generation);
    assert(save(std::string(63,'a')+"\n"));
    accessPending=false;loadAccess(true);
    assert(!strcmp(accessConfig.wifi,"changed Wi-Fi")&&memcmp(previous.web,accessConfig.web,32));
    PASS="existing-pair";
    loadAccess(false);
    assert(!management::initial&&!strcmp(accessConfig.wifi,PASS));
}
