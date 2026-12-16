// Included inside the firmware namespace. The HTTP task exchanges snapshots
// and bounded requests with the Arduino loop. It never changes the radio directly.
#include "field_policy.h"
LinkInfo baseInfo{};
uint32_t confirmedSeq=0;
bool routeStarting();
#if RANGE_N16R8
bool routeChanging();
#endif
constexpr uint8_t BGN=WIFI_PROTOCOL_11B|WIFI_PROTOCOL_11G|WIFI_PROTOCOL_11N;
bool hotspot=false, savedAP=true;
httpd_handle_t server=nullptr;
struct Job {int op,a,b,c,d;};
QueueHandle_t jobs;
struct Sample {
    uint32_t stamp,n,us,gap;
    int8_t down,up;
    uint8_t rate,pwr;
    uint16_t mark;
    uint8_t channel;
    bool secure;
#if RANGE_N16R8
    uint8_t maximum;
#endif
};
constexpr uint32_t MAX_SAMPLES=1024;
struct Log {
    Sample rows[MAX_SAMPLES];
    uint32_t total=0,started=0;
    uint16_t mark=0;
    bool running=false;
};
Log *book;
SemaphoreHandle_t lockData;
struct View {
#if RANGE_N16R8
    TransferDiag diag;
#endif
    uint32_t boot,n,time,age,confirmed,missed,timeout,uptime,heap,lastTest,bytes,sent,rx,elapsed;
    int down,up,us,interval,m,p,cap,clients,testMode,ch,lamp;
    bool saved,busy,waiting,secure,testSecure,local,ap;
    int wanState;
    bool sharing;
    LinkInfo base;
    uint32_t confirmSeq,baseBoot;
    char note[84];
    Sample trail[45];
    unsigned cnt;
};
View *live;
uint32_t lastRx=0,lastOk=0,lost=0,runUntil=0,lastWeb=0,lastId=0,lastSeq=0;
uint8_t testMode=0;
bool testEncrypted=true;
uint32_t resultId=0,testBytes=0,testSent=0,testRx=0,testUs=0;
int down=0,up=0,rtt=0;
bool waiting=false;
char note[84]="Ready";
Header pending{};
uint32_t retryAt=0,expiresAt=0,apAt=0;
bool apWanted=false,apStore=false;

#if RANGE_N16R8
uint8_t roverFlags=0;
unsigned dashboardPort=0;
std::atomic<unsigned> routeFlags{0};
void routeCommand(unsigned);
#endif
uint32_t apFlags(){
    return (hotspot?1:0)|(savedAP?2:0)|((hotspot?WiFi.softAPgetStationNum():0)<<2);
}
void message(const char *s){snprintf(note,sizeof(note),"%s",s);}
void refreshView() {
    if (millis()-lastWeb<100) return;
    lastWeb=millis();
    View v{};
    networkView(v.wanState,v.sharing);
    v.base=baseInfo;v.confirmSeq=confirmedSeq;v.baseBoot=lastId;
    v.local=localLamp;v.ap=hotspot;v.ch=CHANNEL;v.lamp=brightness;v.boot=bootId;v.n=lastSeq;v.time=millis();
    v.age=lastOk?millis()-lastOk:UINT32_MAX;
    v.confirmed=successes;v.missed=lost+attempts-successes;
    v.down=down;v.up=up;v.us=rtt;v.interval=intervalMs;v.m=mode;v.p=powerIdx;
    v.cap=cap;v.clients=WiFi.softAPgetStationNum();v.saved=savedAP;
    v.busy=runUntil&&!due(runUntil);v.waiting=waiting||switching;v.secure=encrypted;v.testSecure=testEncrypted;v.heap=ESP.getFreeHeap();
#if RANGE_N16R8
    v.diag=testDiag;v.waiting|=routeChanging();
#endif
    v.testMode=testMode;v.lastTest=resultId;v.bytes=testBytes;v.sent=testSent;v.rx=testRx;v.elapsed=testUs;
#if RANGE_N16R8
    if(master){
        v.ap=roverFlags&1;v.saved=roverFlags&2;v.clients=roverFlags>>2;
        v.lamp=roverStatus.level;v.local=roverStatus.independent;
        v.n=seq;v.baseBoot=bootId;
    }
#endif
    memcpy(v.note,note,sizeof(note));
    xSemaphoreTake(lockData,portMAX_DELAY);
    unsigned cnt=live->cnt;
    memcpy(live,&v,offsetof(View,trail));live->cnt=cnt;
    xSemaphoreGive(lockData);
}
void addPoint(Sample s){
#if RANGE_N16R8
    s.maximum=s.rate==5?fleet::wifiMax.load():0;
#endif
    xSemaphoreTake(lockData,portMAX_DELAY);
    if(live->cnt==45){memmove(live->trail,live->trail+1,sizeof(Sample)*44);live->cnt--;}
    live->trail[live->cnt++]=s;
    if(book->running){
        s.mark=book->mark;
        book->rows[book->total++%MAX_SAMPLES]=s;
    }
    xSemaphoreGive(lockData);
}
void responseHeaders(httpd_req_t *r,const char *type){
    httpd_resp_set_type(r,type);
}
esp_err_t stylesheet(httpd_req_t *r){
    responseHeaders(r,"text/css");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,(const char*)layoutCSS,sizeof(layoutCSS));
}
esp_err_t rootPage(httpd_req_t *r){
    responseHeaders(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
#if RANGE_N16R8
    if(master&&!setupAP)return httpd_resp_send(r,(const char*)baseHomePageFull,sizeof(baseHomePageFull));
#endif
    return httpd_resp_send(r,(const char*)homePage,sizeof(homePage));
}
esp_err_t getState(httpd_req_t *r){
    View v;
    xSemaphoreTake(lockData,portMAX_DELAY);
    v=*live;
    uint32_t count=book->total;
    bool logging=book->running;
    unsigned mark=book->mark;
    xSemaphoreGive(lockData);
    int displayLed=ledPin,displayUsb=usbLan,initial=management::initial;
#if RANGE_N16R8
    if(master){displayLed=roverStatus.pin;displayUsb=roverStatus.wired;}
#endif
    char *json=(char*)malloc(5400);
    if(!json)return ESP_FAIL;
    int n=snprintf(json,5400,
      "{\"fw\":6,\"rev\":638,\"board\":\"" RP_TARGET "\",\"netver\":3,\"wState\":%d,\"wShare\":%d,\"ota\":%d,\"bootPending\":%d,\"pct\":%u,\"tunnel\":%d,\"iptx\":%u,\"iprx\":%u,\"ipdrop\":%u,\"ledPin\":%d,\"localLamp\":%d,\"factoryAccess\":%d,\"ap\":%d,\"usbLan\":%d,\"ch\":%d,\"lamp\":%d,\"enc\":%d,\"testenc\":%d,\"boot\":%lu,\"seq\":%lu,\"ms\":%lu,\"age\":%lu,\"ok\":%lu,\"miss\":%lu,"
      "\"down\":%d,\"up\":%d,\"us\":%d,\"interval\":%d,\"mode\":%d,\"power\":%d,"
      "\"baseRev\":%u,\"baseBoot\":%lu,\"confirmedSeq\":%lu,\"rateRequest\":%lu,\"rateSaved\":%u,\"correcting\":%u,"
      "\"cap\":%d,\"clients\":%d,\"saved\":%d,\"busy\":%d,\"pending\":%d,\"heap\":%lu,"
      "\"testmode\":%d,\"test\":%lu,\"bytes\":%lu,\"sent\":%lu,\"rx\":%lu,\"elapsed\":%lu,"
      "\"logging\":%d,\"count\":%lu,\"mark\":%u,\"note\":\"%s\",\"history\":[",
      v.wanState,int(v.sharing),phaseCode(),int(pendingBoot()),otaProgress(),int(tunnelActive),ipTx.load(),ipRx.load(),ipDrops.load(),displayLed,v.local,initial,v.ap,displayUsb,v.ch,v.lamp,v.secure,v.testSecure,v.boot,v.n,v.time,v.age,v.confirmed,v.missed,v.down,v.up,v.us,v.interval,v.m,v.p,
      v.base.revision,v.baseBoot,v.confirmSeq,v.base.request,v.base.saved,v.base.correcting,
      v.cap,v.clients,v.saved,v.busy,v.waiting,v.heap,v.testMode,v.lastTest,v.bytes,v.sent,v.rx,v.elapsed,
      logging,count,mark,v.note);
    for(unsigned i=0;i<v.cnt && n<int(5400-620);i++){
        auto &s=v.trail[i];
        n+=snprintf(json+n,5400-n,"%s[%d,%d,%lu,%lu,%lu,%lu,%u,%u,%u,%d"
#if RANGE_N16R8
            ",%u"
#endif
            "]",i?",":"",s.down,s.up,s.us,s.gap,s.n,s.stamp,s.rate,s.pwr,s.channel,int(s.secure)
#if RANGE_N16R8
            ,unsigned(s.maximum)
#endif
        );
    }
#if RANGE_N16R8
    if(v.testMode==5&&v.lastTest){
        const auto &d=v.diag;
        n+=snprintf(json+n,5400-n,"],\"testWifi\":{\"failed\":%lu,\"overflow\":%lu,\"auth\":%lu,\"stale\":%lu,\"invalid\":%lu,\"errors\":%lu,\"peak\":%lu}",
            d.failed,d.overflow,d.auth,d.stale,d.invalid,d.errors,d.peak);
    }else json[n++]=']';
    uint32_t net=r?ntohl(management::socketIP(httpd_req_to_sockfd(r),true))>>8:0;
    n+=snprintf(json+n,5400-n,",\"routeFlags\":%u,\"subnet\":%u,\"wifiLink\":%u,\"wifiMax\":%u,\"viaPeer\":%u",routeFlags.load(),unsigned(roverNet),unsigned(fleet::wifi.load()),fleet::wifiMax.load(),
        unsigned(r&&(master?fieldNet(net):net!=(0xc0a800u+roverNet))));
    if(buffers::expanded&&!setupAP)
        n+=snprintf(json+n,5400-n,",\"httpSaved\":%u,\"httpActive\":%u",
            unsigned(management::plainWanted.load()),unsigned(management::plainReady.load()));
    if(master){
        n+=snprintf(json+n,5400-n,",\"isBase\":1,\"roverRev\":%u,\"forward\":%u,\"roverWalk\":%u}",
          unsigned(roverStatus.revision),dashboardPort,unsigned(roverStatus.walking));
    }else{strcpy(json+n,"}");n++;}
#else
    {strcpy(json+n,"]}");n+=2;}
#endif
    esp_err_t err=ESP_OK;
    if(r){responseHeaders(r,"application/json");err=httpd_resp_send(r,json,n);}
    else logfUSB("RP %s\n",json);
    free(json);return err;
}
esp_err_t download(httpd_req_t *r){
    // Freeze a consistent snapshot before starting a potentially slow download.
    xSemaphoreTake(lockData,portMAX_DELAY);
    uint32_t total=book->total, count=std::min(total,MAX_SAMPLES);
    Sample *copy=(Sample*)(buffers::expanded?ps_malloc(sizeof(Sample)*count):malloc(sizeof(Sample)*count));
    if(copy)for(uint32_t i=0;i<count;i++)copy[i]=book->rows[(total-count+i)%MAX_SAMPLES];
    xSemaphoreGive(lockData);
    if(!r&&count&&!copy){logLineUSB("RP ERROR");return ESP_FAIL;}
    if(!copy&&count)return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Try again");
    if(r){responseHeaders(r,"text/csv");
    httpd_resp_set_hdr(r,"Content-Disposition","attachment; filename=RangePair-walk.csv");}
    else logLineUSB("RP CSV");
    auto emit=[&](const char *p,int len)->esp_err_t{if(r)return httpd_resp_send_chunk(r,p,len);Serial.write((const uint8_t*)p,len);
#if RANGE_USB_NCM
        if(UsbLan::terminal())UsbLan::serial.write((const uint8_t*)p,len);
#endif
        return ESP_OK;};
    char buf[1300];
    int n=snprintf(buf,sizeof(buf),"%s_ms,seq,mode,power,down_dBm,up_dBm,rtt_us,confirmed,missing_before,marker,channel,espnow_encrypted\n",master?"base":"rover");
    esp_err_t err=ESP_OK;
    for(uint32_t i=0;i<count;i++){
        Sample &s=copy[i];
        if(n>1100){err=emit(buf,n);n=0;if(err)break;}
        n+=snprintf(buf+n,sizeof(buf)-n,"%lu,%lu,%s,%s,%d,%d,%lu,%d,%lu,%u,%u,%d\n",s.stamp,s.n,
#if RANGE_N16R8
             s.rate==5?(s.maximum==11?"wifi11":s.maximum==54?"wifi54":"wifi"):modes[s.rate].name,
#else
             modes[s.rate].name,
#endif
             powers[s.pwr].name,s.down,s.up,s.us,s.us!=0,s.gap,s.mark,s.channel,int(s.secure));
    }
    free(copy);
    if(!err&&n)err=emit(buf,n);
    if(!r){logLineUSB("RP END");return err;}
    return err?err:httpd_resp_send_chunk(r,nullptr,0);
}
bool queueJob(const char* body);
esp_err_t controlWeb(httpd_req_t *r){
    char value[8],body[64]={};
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",value,sizeof(value))!=ESP_OK ||
       strcmp(value,"1") || r->content_len==0 || r->content_len>=sizeof(body))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid request");
    size_t pos=0;
    while(pos<r->content_len){
        int n=httpd_req_recv(r,body+pos,r->content_len-pos);
        if(n<=0)return ESP_FAIL;
        pos+=n;
    }
    if(strlen(body)!=r->content_len||!queueJob(body))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check settings or wait");
    return httpd_resp_sendstr(r,"Queued");
}
bool queueJob(const char* body){
    Job j{};
    char tail;
    if(sscanf(body,"%d %d %d %d %d %c",&j.op,&j.a,&j.b,&j.c,&j.d,&tail)!=5 ||
       j.op<1||j.op>13||(j.op==13&&(j.a<0||j.a>(RANGE_N16R8?5:1)||j.b||j.c||j.d))||(j.op==12&&(j.a<0||j.a>1000||j.b||j.c||j.d))||(j.op==11&&(j.a<0||j.a>1000||j.b||j.c||j.d))||(j.op==10&&((j.a!=0&&j.a!=1)||j.b!=1||j.c||j.d))||(j.op==9&&(j.a<1||j.a>11||j.b!=1))||
       (j.op==1 && (j.a<0||j.a>=5||j.b<0||j.b>=4||j.c<250||j.c>2000||(j.d!=0&&j.d!=1)))||
       (j.op==2 && (j.a<1||j.a>60||j.b<1||j.b>230))||
       (j.op==7 && ((j.a!=0&&j.a!=1)||(j.b!=0&&j.b!=1))))
        return false;
#if RANGE_N16R8
    if(roverNet>4&&(j.op==1||j.op==2||j.op==9||j.op==10||j.op==13))return false;
    if(fleet::checkingRate)return false;
    if(fleet::wifi&&(j.op==9||j.op==10))return false;
#endif
    bool pause=false;
#if RANGE_N16R8
    pause=!master&&j.op==9&&j.a!=CHANNEL;
#endif
    if(updating()||(tunnelActive&&!pause&&!fieldPolicy::allowedInTunnel(j.op)))return false;
#if RANGE_N16R8
    if(master&&((j.op==10&&tunnelActive)||(lights::benchmarkActive&&j.op!=8)))return false;
#endif
    return jobs&&xQueueSend(jobs,&j,0);
}
// Separate browser handoff key. Never expose the signing or radio keys.
esp_err_t transferKey(httpd_req_t *r){
    char value[8];
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",value,sizeof(value))!=ESP_OK||strcmp(value,"1"))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Open Firmware");
    static const uint8_t context[]="RangePair transfer v1";
    uint8_t digest[32];
    if(mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),authKey,sizeof(authKey),
                       context,sizeof(context)-1,digest))return ESP_FAIL;
    httpd_resp_set_type(r,"application/octet-stream");
    return httpd_resp_send(r,(const char*)digest,sizeof(digest));
}
#include "access.h"
#if RANGE_N16R8
std::atomic<int> httpChange{0};
esp_err_t changeHttp(httpd_req_t *r){
    char header[8],mode;
    if(!buffers::expanded||setupAP||updating()||r->content_len!=1||
       httpd_req_get_hdr_value_str(r,"X-RangePair",header,sizeof(header))!=ESP_OK||
       strcmp(header,"1")||httpd_req_recv(r,&mode,1)!=1||(mode!='0'&&mode!='1'))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check the dashboard setting");
    int idle=0;
    if(!httpChange.compare_exchange_strong(idle,mode=='1'?1:-1))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Change in progress");
    return httpd_resp_sendstr(r,"Queued");
}
#endif
bool startHttp(){
    httpd_uri_t routes[]={
        {"/layout.css",HTTP_GET,stylesheet,nullptr},
        {"/access",HTTP_GET,accessPage,nullptr},{"/access",HTTP_POST,saveAccess,nullptr},
        {"/transfer",HTTP_POST,transferKey,nullptr},
#if RANGE_N16R8
        {"/http-mode",HTTP_POST,changeHttp,nullptr},
        {"/cancel",HTTP_POST,cancelRelay,nullptr},{"/identity",HTTP_GET,identityDigest,nullptr},
#endif
        {"/rtk",HTTP_GET,correctionPage,nullptr},{"/rtk/state",HTTP_GET,correctionGet,nullptr},
        {"/rtk",HTTP_POST,correctionPost,nullptr},{"/update",HTTP_POST,otaPost,nullptr},{"/",HTTP_GET,rootPage,nullptr},{"/state",HTTP_GET,getState,nullptr},
        {"/walk.csv",HTTP_GET,download,nullptr},{"/cmd",HTTP_POST,controlWeb,nullptr}};
    return management::start(&server,routes,false);
}
bool setHotspot(bool on,bool save){
    if(usbLan){message("USB Ethernet active. Use lan wifi on the console.");return false;}
    if(on!=hotspot){
        if(on){
#if RANGE_N16R8
            if(roverNet!=4){
                IPAddress ip(192,168,roverNet,1);
                if(!WiFi.enableAP(true)||!WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0)))return false;
            }
#endif
            if(!WiFi.softAP(SSID,accessConfig.wifi,CHANNEL,0,3,false,WIFI_AUTH_WPA2_PSK) ||
               esp_wifi_set_protocol(WIFI_IF_AP,BGN)!=ESP_OK || !startHttp()){
                management::stop(&server);
                WiFi.enableAP(false);logLineUSB("ERROR hotspot startup");return false;
            }
        }else{
            management::stop(&server);
            if(!WiFi.enableAP(false)){startHttp();return false;}
        }
        hotspot=on;
        ESP_ERROR_CHECK(esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR));
#if RANGE_N16R8
        if(!fleet::wifi)
#endif
        ESP_ERROR_CHECK(esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE));
        if(!configure(mode,powerIdx))return false;
        WiFi.setSleep(false);
    }
    if(save){
        if(prefs.putBool("ap",on)!=1){message("Hotspot save failed");return false;}
        savedAP=on;
    }
    logfUSB("HOTSPOT active=%d saved=%d ip=%s\n",hotspot,savedAP,WiFi.softAPIP().toString().c_str());
    message(save?"Hotspot preference saved":"Hotspot updated");return true;
}
void scheduleAP(bool on,bool save,unsigned delayMs=150){
    apWanted=on;apStore=save;apAt=millis()+delayMs;
}


Sample point{};
bool openPoint=false;
void finishPoint(){
    if(openPoint){addPoint(point);openPoint=false;}
}
// Apply credentials without tearing down the IP tunnel or HTTPS server.
bool rekeyHotspot(){
    wifi_config_t conf{};
    if(esp_wifi_get_config(WIFI_IF_AP,&conf)!=ESP_OK)return false;
    memset(conf.ap.password,0,sizeof(conf.ap.password));
    strlcpy(reinterpret_cast<char*>(conf.ap.password),accessConfig.wifi,sizeof(conf.ap.password));
    if(esp_wifi_set_config(WIFI_IF_AP,&conf)!=ESP_OK)return false;
    esp_wifi_deauth_sta(0);
    return true;
}
#if RANGE_N16R8
bool tunnelSettled();
#endif
void roverService(){
    if(accessPending&&due(accessAt)){
        bool restart=hotspot&&strcmp(accessConfig.wifi,nextAccess.wifi);
        accessConfig=nextAccess;
        accessPending=false;
        if(restart&&!rekeyHotspot()){
            logLineUSB("ERROR restart Wi-Fi to apply password");
            if(!setHotspot(false,false)||!setHotspot(true,false))message("Restart rover to apply hotspot password.");
        }
    }
    if(openPoint&&millis()-point.stamp>450)finishPoint();
    if(runUntil && due(runUntil)){runUntil=0;message("Test timed out. Check the radio link.");}
    if(apAt && due(apAt) && !runUntil){apAt=0;setHotspot(apWanted,apStore);}
    Job j;
#if RANGE_N16R8
    // Disarm the tunnel on both boards before requesting a manual retune.
    // Wait for a fresh confirmation on either the new or rolled-back channel.
    static Job move{};
    static uint32_t resumeBy=0,priorSeq=0;
    static bool resuming=false;
    bool ready=false;
    if(resuming){
        if(due(resumeBy)){
            move={};resuming=false;message("Channel unconfirmed. Check link and restart tunnel.");
        }else if(move.op&&tunnelSettled()){
            j=move;move={};ready=true;
        }else if(!move.op&&!waiting&&!switching&&confirmedSeq!=priorSeq&&lastOk&&millis()-lastOk<2000){
            resuming=false;setTunnelRequest(true);
        }
    }
    if(ready||xQueueReceive(jobs,&j,0)){
        if(j.op==13&&!j.a){resuming=false;move={};}
        if(resuming&&!ready&&!(j.op==13&&!j.a)){message("Wait for the channel move");return;}
        if(j.op==9&&tunnelActive){
            int state;bool sharing;networkView(state,sharing);
            if(state==3||waiting||book->running||j.a==CHANNEL||!encrypted||!lastOk||millis()-lastOk>5000){
                message("Channel unavailable. Check base Wi-Fi and link.");return;
            }
            move=j;resuming=true;resumeBy=millis()+30000;setTunnelRequest(false);return;
        }
        if(resuming)priorSeq=confirmedSeq;
#else
    if(xQueueReceive(jobs,&j,0)){
#endif
        if(j.op==13){
#if RANGE_N16R8
            routeCommand(j.a);
#else
            setTunnelRequest(j.a);
#endif
        }
        else if(j.op==3&&(routeStarting()||book->running))message("Finish the walk or stop the tunnel first.");
        else if(j.op==12){
            if(saveBrightness(j.a)&&(localLamp||prefs.putBool("lampLocal",true)==1)){
                localLamp=true;message("Rover LED saved independently");
            }else message("LED save failed");
        }else if(j.op==10&&(book->running||apAt||bool(j.a)==encrypted||!lastOk||millis()-lastOk>5000))
            message("Check link, finish walk and select the other encryption mode.");
        else if(j.op==9&&(book->running||apAt||j.a==CHANNEL))message("Finish your walk and choose a different channel.");
        else if(j.op==7)scheduleAP(j.a,j.b,800);
        else if(j.op>=3&&j.op<=5){
            xSemaphoreTake(lockData,portMAX_DELAY);
            if(j.op==3){book->running=true;book->total=book->mark=0;book->started=millis();message("Recording on the rover");}
            if(j.op==4){book->running=false;message("Walk stopped. Download your CSV before rebooting.");}
            if(j.op==5&&book->running){book->mark++;message("Waypoint added");}
            xSemaphoreGive(lockData);
        }else if(j.op==6){pulse(3000);message("Rover LED on for 3 seconds");}
        else if(j.op==8&&!runUntil)message("Test already finished.");
        else if(fieldPolicy::remoteBusy(j.op,waiting,runUntil!=0))message("Busy. Wait for the current action.");
        else{
            pending=frame(j.op==11?LED_REQ:j.op==1?REMOTE_SET:j.op==2?REMOTE_TEST:(j.op==9||j.op==10)?CH_REQ:REMOTE_STOP,esp_random()|1);
            if(j.op==1){baseInfo.request=0;baseInfo.saved=0;pending.mode=j.a;pending.power=j.b;pending.count=j.c|(j.d<<16);}
            else if(j.op==11){pending.seq=j.a;pending.count=lastId;}
            else if(j.op==9)pending.seq=j.a;
            else if(j.op==10){pending.seq=j.a?ENC_ON:ENC_OFF;pending.count=lastId;}
            else if(j.op==2){pending.count=j.a;pending.seq=j.b;}
            waiting=true;retryAt=millis();expiresAt=millis()+3500;
            message("Requesting master");
        }
    }
    if(waiting && due(expiresAt)){waiting=false;message("No master response. Move closer and retry.");}
    if(waiting&&due(retryAt)){
        sendFrame(pending);retryAt=millis()+420;
    }
    refreshView();
}
