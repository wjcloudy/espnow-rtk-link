#pragma once
#if RANGE_USB_NCM
// Opt-in S3 base control plane. HTTPS uses the pair credentials. Only the
// local station address and directly connected subnet pass management::guard.
namespace homeConsole {
static char network[33];
static uint32_t refreshAt=0;
static bool loaded=false;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static char snapshot[352]="{}";
static Job job{};
static unsigned request=0,result=0;
bool enable(const char* arg){
    if(!arg||setupAP||updating())return false;
    if(!strcmp(arg,"on")){
        if(!uplink||stationBusy()||!wan::saved.ssid[0]||
           !prefs.putString("homeWeb",wan::saved.ssid))return false;
    }else if(!strcmp(arg,"off")){
        if(prefs.isKey("homeWeb")&&!prefs.remove("homeWeb"))return false;
    }else return false;
    loaded=false;refreshAt=0;return true;
}
esp_err_t page(httpd_req_t* r){
    httpd_resp_set_type(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
    return httpd_resp_send(r,(const char*)baseHomePage,sizeof(baseHomePage));
}
esp_err_t state(httpd_req_t* r){
    char copy[sizeof(snapshot)];
    portENTER_CRITICAL(&lock);
    memcpy(copy,snapshot,sizeof(copy));
    portEXIT_CRITICAL(&lock);
    httpd_resp_set_type(r,"application/json");
    return httpd_resp_sendstr(r,copy);
}
esp_err_t action(httpd_req_t* r){
    char token[8],body[28]={},extra;
    Job j{};
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",token,sizeof(token))!=ESP_OK||strcmp(token,"1")||
       !r->content_len||r->content_len>=sizeof(body)||!receiveHttp(r,body,r->content_len)||
       strspn(body,"0123456789 ")!=r->content_len||
       sscanf(body,"%1d %1d %1d %4d %1d%c",&j.op,&j.a,&j.b,&j.c,&j.d,&extra)!=5||
       !((j.op==1&&valid(j.a,j.b)&&j.c>=250&&j.c<=2000&&j.d<=1)||
         (j.op==2&&j.a<=1&&!j.b&&!j.c&&!j.d)))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid control");
    portENTER_CRITICAL(&lock);
    bool ok=!job.op&&!updating();
    if(ok)job=j;
    portEXIT_CRITICAL(&lock);
    if(!ok)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Busy");
    return httpd_resp_sendstr(r,"Queued");
}
#if RANGE_N16R8
// Queue work on the Arduino task. HTTP never writes NVS, changes the radio or
// owns the UART directly. Use the existing controller for those operations.
void service(Job j,bool busy,bool connected){
    static uint32_t controlSeq=0;
    if(busy||updating()||(tunnelActive&&j.op!=14&&!fieldPolicy::allowedInTunnel(j.op))){
        message("Busy. Check the tunnel and radio.");return;
    }
    if(j.op>=3&&j.op<=5){
        xSemaphoreTake(lockData,portMAX_DELAY);
        if(j.op==3&&!routeStarting()&&!book->running){
            book->running=true;book->total=book->mark=0;book->started=millis();message("Recording at base");
        }else if(j.op==4){book->running=false;message("Walk stopped. Export before reboot.");}
        else if(j.op==5&&book->running){book->mark++;message("Waypoint added");}
        xSemaphoreGive(lockData);return;
    }
    if(j.op==13){
        if((j.a&1)&&(book->running||roverStatus.walking)){message("Finish the walk first.");return;}
        routeCommand(j.a);return;
    }
    if(!connected){message("Waiting for rover");return;}
    if(j.op==9){
        if(uplink||book->running||roverStatus.walking||tunnelActive)message("Check Wi-Fi, walks and tunnel first");
        else switchPair(j.a);
        return;
    }
    if(j.op==1){
        request=esp_random()|1;result=0;
        if(beginRadioTrial(j.a,j.b,j.c,j.d,request))message("Checking radio settings");
        else {request=0;message("Radio change failed");}
    }else if(j.op==10){
        if(!book->running&&!roverStatus.walking&&j.a!=encrypted)switchPair(j.a?ENC_ON:ENC_OFF);
    }else if(j.op==2){
        if(book->running||roverStatus.walking||correctionsEnabled()){message("Finish walks and stop RTCM first");return;}
        runUntil=millis()+j.a*1000+5000;lastWeb=millis()-100;message("Testing throughput");refreshView();
        message("Test unconfirmed");benchmark(j.a,j.b);runUntil=0;
    }else if(j.op==6||j.op==7||j.op==11||j.op==12||j.op==14){
        if(!corrections::linked()||roverStatus.revision<626){message("Check rover version and encryption");return;}
        Header h=frame(ROVER_CONTROL,corrections::remoteBoot,++controlSeq,bootId);
        bool ack=false;
        for(int i=0;i<3&&!ack;i++)ack=sendFrame(h,sizeof(j),&j);
        message(ack?"Sent to rover. Check live settings.":"No rover acknowledgement");
    }
}
#endif
void tick(){
    if(refreshAt&&!due(refreshAt))return;
    refreshAt=millis()+250;
    if(!loaded){
        memset(network,0,sizeof(network));
        if(prefs.isKey("homeWeb"))prefs.getString("homeWeb",network,sizeof(network));
        loaded=true;
    }
    // Removing or replacing the saved profile revokes the opt-in too.
    if(network[0]&&strcmp(network,wan::saved.ssid)){
        prefs.remove("homeWeb");
        memset(network,0,sizeof(network));
    }
    bool on=network[0]&&uplink&&WiFi.status()==WL_CONNECTED;
    uint32_t addr=on?uint32_t(WiFi.localIP()):0,mask=on?uint32_t(WiFi.subnetMask()):0;
    bool local=false;
#if RANGE_N16R8
    local=jobs&&(usbLan||apMaster);
    management::airAccess=encrypted&&tunnelActive;
#endif
    if(!mask)addr=0;
    if(addr!=management::homeIP||mask!=management::homeMask||local!=management::localBase){
        // Stop before clearing access constraints, including on DHCP changes.
        if(server)management::stop(&server);
        management::homeIP=management::homeMask=0;
        management::localBase=false;
        portENTER_CRITICAL(&lock);job={};portEXIT_CRITICAL(&lock);
#if !RANGE_N16R8
        if(!addr||!mask)return;
#endif
    }
    Job j;
    portENTER_CRITICAL(&lock);
    j=job;job={};
    portEXIT_CRITICAL(&lock);
    bool live=lastOk&&millis()-lastOk<5500;
    bool busy=trial||stationBusy()||updating()||probing||directProbe||switching||alternate||pendingBoot()||runUntil;
#if RANGE_N16R8
    if(jobs&&!j.op){
        Job task;
        if(xQueueReceive(jobs,&task,0))service(task,busy,live);
    }
#endif
    if(j.op){
        result=0;request=0;
        if(busy||(!live&&(j.op==1||j.a)))result=3;
        else if(j.op==2){
#if RANGE_N16R8
            routeCommand(j.a);
#else
            setTunnelRequest(j.a);
#endif
        }
        else{
            request=esp_random()|1;
            if(!beginRadioTrial(j.a,j.b,j.c,j.d,request)){request=0;result=3;}
        }
    }
    if(request&&!trial){
        result=baseInfo.request!=request?4:baseInfo.saved==2?5:baseInfo.saved?2:1;
        request=0;
#if RANGE_N16R8
        message(result==4?"Radio rolled back":result==5?"Radio active. Save failed":result==2?"Radio saved":"Radio confirmed");
#endif
    }
    unsigned port=0;
    for(unsigned i=0;i<forwards::slots;i++){
        const auto &f=installed.list[i];
        if((forwardMask&(1u<<i))&&f.proto==6&&f.host==1&&f.inside==443)port=f.outside;
    }
#if RANGE_N16R8
    dashboardPort=port;
    waiting=trial||requestTunnel||request;
    if(jobs)refreshView();
#endif
    char buf[sizeof(snapshot)];
    snprintf(buf,sizeof(buf),
      "{\"rev\":%u,\"boot\":%u,\"ch\":%u,\"m\":%u,\"p\":%u,\"ms\":%u,\"on\":%u,\"link\":%u,\"port\":%u,"
      "\"enc\":%u,\"busy\":%u,\"result\":%u,\"ota\":%d,\"pct\":%u,\"trial\":%u,\"init\":%u,\"waiting\":%u}",
      unsigned(RELEASE_ID),unsigned(bootId),CHANNEL,mode,powerIdx,intervalMs,int(tunnelActive),live,port,
      int(encrypted),busy,result,phaseCode(),otaProgress(),trial,!accessConfig.generation&&!strcmp(PASS,setupWifi),requestTunnel);
    portENTER_CRITICAL(&lock);
    memcpy(snapshot,buf,sizeof(snapshot));
    portEXIT_CRITICAL(&lock);
    if(!addr&&!local)return;
    if(!server){
        management::localBase=local;
        management::homeIP=addr;management::homeMask=mask;
        httpd_uri_t routes[]={
#if RANGE_N16R8
            {"/fleet",HTTP_GET,fleet::api,nullptr},{"/fleet",HTTP_POST,fleet::api,nullptr},
            {"/",HTTP_GET,rootPage,nullptr},
            {"/compact",HTTP_GET,page,nullptr},
            {"/layout.css",HTTP_GET,stylesheet,nullptr},
            {"/state",HTTP_GET,getState,nullptr},{"/cmd",HTTP_POST,controlWeb,nullptr},
            {"/walk.csv",HTTP_GET,download,nullptr},
            {"/rtk",HTTP_GET,correctionPage,nullptr},{"/rtk/state",HTTP_GET,correctionGet,nullptr},
            {"/rtk",HTTP_POST,correctionPost,nullptr},
            {"/transfer",HTTP_POST,transferKey,nullptr},
#if RANGE_N16R8
        {"/http-mode",HTTP_POST,changeHttp,nullptr},
        {"/cancel",HTTP_POST,cancelRelay,nullptr},{"/identity",HTTP_GET,identityDigest,nullptr},
#endif
#else
            {"/",HTTP_GET,page,nullptr},
#endif
            {"/base",HTTP_GET,state,nullptr},
            {"/base",HTTP_POST,action,nullptr},{"/update",HTTP_POST,otaPost,nullptr}};
#if RANGE_N16R8
        if(!jobs){
            // Keep the compact recovery controls available if PSRAM failed.
            httpd_uri_t compact[]={{"/",HTTP_GET,page,nullptr},{"/base",HTTP_GET,state,nullptr},
                {"/base",HTTP_POST,action,nullptr},{"/update",HTTP_POST,otaPost,nullptr}};
            if(management::start(&server,compact,true))return;
        }else
#endif
        if(management::start(&server,routes,true))return;
        management::homeIP=management::homeMask=0;
        management::localBase=false;
        refreshAt=millis()+7000;
    }
}
}
#endif
