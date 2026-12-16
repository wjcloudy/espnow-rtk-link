// Rover owns both passwords. Save one record, then hand it to the loop.
// The HTTP task owns management::expected while HTTPS is running.
struct AccessConfig {
    uint32_t generation;
    char wifi[64];
    uint8_t web[32];
};
AccessConfig accessConfig{},nextAccess{};
std::atomic<bool> accessPending{false};
uint32_t accessAt=0;
constexpr char setupWifi[]="RangePair-Setup",setupWeb[]="RangePair-Admin";
bool passOK(const char *s){
    if(strlen(s)<8||strlen(s)>63||!strcmp(s,setupWifi)||!strcmp(s,setupWeb))return false;
    for(;*s;s++)if(*s<32||*s>126)return false;
    return true;
}
bool validAccess(const AccessConfig &a){
    return a.generation&&!a.wifi[63]&&passOK(a.wifi);
}
void loadAccess(bool storage){
    management::machineKey(authKey);
    if(!storage||prefs.getBytesLength("access")!=sizeof(accessConfig)||
       prefs.getBytes("access",&accessConfig,sizeof(accessConfig))!=sizeof(accessConfig)||
       !validAccess(accessConfig)){
        accessConfig={};
        strlcpy(accessConfig.wifi,PASS,sizeof(accessConfig.wifi));
        if(!strcmp(PASS,setupWifi)){
            management::password(setupWeb,accessConfig.web);
#if RANGE_N16R8
            management::initial=true;
#else
            management::initial=!master;
#endif
        }else management::digest(dashAuth,accessConfig.web);
    }
    memcpy(management::expected,accessConfig.web,32);
}
esp_err_t accessPage(httpd_req_t *r){
    httpd_resp_set_type(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,(const char*)passwordPage,sizeof(passwordPage));
}
esp_err_t saveAccess(httpd_req_t *r){
    char flag[4],body[128]={};
    auto reject=[&](const char* reason){
        httpd_resp_set_hdr(r,"Connection","close");
        httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,reason);
        return ESP_FAIL;
    };
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",flag,sizeof(flag))!=ESP_OK||
       strcmp(flag,"1")||!r->content_len||r->content_len>=sizeof(body))return reject("Invalid request");
    for(unsigned pos=0;pos<r->content_len;){
        int n=httpd_req_recv(r,body+pos,r->content_len-pos);
        if(n<=0)return ESP_FAIL;
        pos+=n;
    }
#if RANGE_N16R8
    if(fleet::wifi)return reject("Return to ESP-NOW before changing hotspot credentials.");
#endif
    if(accessPending||updating()||pendingBoot()||runUntil||book->running)
        return reject("Finish the update, test or walk first.");
    char *wifi=strchr(body,'\n');
    if(!wifi||strlen(body)!=r->content_len)return reject("Invalid request");
    *wifi++=0;
    if((!*body&&!*wifi)||(management::initial&&(!*body||!*wifi))||
       (*body&&!passOK(body))||(*wifi&&!passOK(wifi)))
        return reject("Choose two new passwords on first use, each 8 to 63 printable characters.");
    AccessConfig change=accessConfig;
    if(*wifi)strlcpy(change.wifi,wifi,sizeof(change.wifi));
    if(*body)management::password(body,change.web);
    uint8_t check[32];
    management::password(change.wifi,check);
    if(!mbedtls_ct_memcmp(check,change.web,32))return reject("Use different passwords.");
    change.generation=esp_random()|1;
    if(prefs.putBytes("access",&change,sizeof(change))!=sizeof(change))return reject("Could not save.");
    memcpy(management::expected,change.web,32);
    management::initial=false;
    nextAccess=change;
    accessAt=millis()+1500;
    accessPending=true;
    return httpd_resp_sendstr(r,"Saved");
}
