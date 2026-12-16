struct Change {
    enum Action { Register,Cast,Compare,Delivery,Mode,Rate } action;
    unsigned index,duration;
    uint16_t port;
    uint8_t address[6];
    caster::Config caster;
};
QueueHandle_t changes;
SemaphoreHandle_t snapshotLock;
char snapshot[1800]="{}";
bool parseChange(const char* body,Change& j){
    unsigned num=0,port=0;char more;
    if(!strcmp(body,"wifimax 0")||!strcmp(body,"wifimax 11")||!strcmp(body,"wifimax 54")){
        j.action=Change::Rate;j.duration=atoi(body+8);return true;
    }
    if(!strcmp(body,"mode wifi")||!strcmp(body,"mode espnow")){
        j.action=Change::Mode;j.duration=body[5]=='w';return true;
    }
    if(!strcmp(body,"group 0")||!strcmp(body,"group 1")){
        j.action=Change::Delivery;j.duration=body[6]-'0';return true;
    }
    if(!strncmp(body,"wifi ",5)&&strlen(body+5)<=4&&strspn(body+5,"0123456789")==strlen(body+5)&&
       sscanf(body,"wifi %u%c",&num,&more)==1&&(!num||(num>=30&&num<=7200))){
        j.action=Change::Compare;j.duration=num;return true;
    }
    j.action=Change::Cast;
    if(!strcmp(body,"caster off"))return true;
    char mount[33],user[25],pass[64];
    if(sscanf(body,"caster %32s %24s %63s%c",mount,user,pass,&more)==3)
        return caster::credentials(j.caster,mount,user,pass);
    j.action=Change::Register;
    char mac[13]{};
    if(strncmp(body,"peer ",5)||strlen(body)<21||body[6]!=' '||body[19]!=' '||
        strlen(body+20)>5||strspn(body+20,"0123456789")!=strlen(body+20)||
        sscanf(body,"peer %u %12[0-9a-fA-F] %u%c",&num,mac,&port,&more)!=3||num<2||num>4||strlen(mac)!=12||
        (port&&(port<1024||port>49151||port==2101||port==5090)))return false;
    for(int i=0;i<6;i++){
        unsigned v;if(sscanf(mac+i*2,"%2x",&v)!=1)return false;
        j.address[i]=v;
    }
    j.index=num-2;j.port=port;
    return !(j.address[0]&1)&&memcmp(j.address,MASTER,6)&&memcmp(j.address,ROVER,6);
}
esp_err_t api(httpd_req_t* r){
    if(!changes||!master||!buffers::expanded)return ESP_FAIL;
    if(r->method==HTTP_GET){
        char buf[sizeof(snapshot)];xSemaphoreTake(snapshotLock,portMAX_DELAY);
        memcpy(buf,snapshot,sizeof(buf));xSemaphoreGive(snapshotLock);
        responseHeaders(r,"application/json");return httpd_resp_sendstr(r,buf);
    }
    char flag[8],body[156]{};
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",flag,sizeof(flag))!=ESP_OK||strcmp(flag,"1")||
        !r->content_len||r->content_len>=sizeof(body)||
        fieldNet(ntohl(management::socketIP(httpd_req_to_sockfd(r),true))>>8))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Use the direct base dashboard");
    size_t n=0;
    while(n<r->content_len){
        int got=httpd_req_recv(r,body+n,r->content_len-n);
        if(got<=0)return ESP_FAIL;
        n+=got;
    }
    Change j{};
    bool ok=n==strlen(body)&&!(management::cleartext(r)&&!strncmp(body,"caster ",7))&&parseChange(body,j);
    memset(body,0,sizeof(body));
    if(!ok||!xQueueSend(changes,&j,0))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check inputs or retry");
    return httpd_resp_sendstr(r,"Queued");
}
void applyChange(Change& j){
    if(updating()||pendingBoot()||probing||directProbe||trial||setupAP||runUntil||switching){reason="Busy. Retry when idle.";return;}
    if(checkingRate||transition.saving||lanRestart){reason="Wait for the current change to finish.";return;}
    if(j.action==Change::Rate){changeRate(j.duration);return;}
    if(j.action==Change::Mode){
        if(!j.duration)returnToNow();
        else if(!compare(0))reason="Connect every updated rover over encrypted ESP-NOW before switching";
        return;
    }
    if(j.action==Change::Compare){
        if(!j.duration)returnToNow();
        else if(!compare(j.duration))reason="Connect the updated primary rover over encrypted ESP-NOW first.";
        return;
    }
    if(j.action==Change::Delivery){
        if(prefs.putBool("rtcmGroup",j.duration)!=1){reason="Storage error";return;}
        oneCopy=j.duration;reason=oneCopy?"Shared RTCM enabled when receivers are ready":"Individual delivery saved";
        return;
    }
    if(j.action==Change::Cast){
        for(const auto& f:wan::saved.rules.list)if(f.transport()==6&&f.outside==2101&&j.caster.mount[0]){
            reason="Remove the TCP 2101 forward first";return;
        }
        if(prefs.putBytes("caster1",&j.caster,sizeof(j.caster))!=sizeof(j.caster)){reason="Save failed";return;}
        caster::stop();caster::cfg=j.caster;reason=caster::cfg.mount[0]?"Caster saved":"Caster stopped";return;
    }
    if(!encrypted||wifi||tunnelActive||requestTunnel||!buffers::expanded||stationBusy()){reason="Pause IP routing and return to encrypted ESP-NOW first.";return;}
    Registry next=registry;
    uint8_t empty[6]{};
    if(!memcmp(j.address,empty,6))j.port=0;
    else{
        for(int i=0;i<extra;i++)if(unsigned(i)!=j.index&&
            ((!memcmp(next.mac[i],j.address,6))||(j.port&&next.port[i]==j.port))){reason="Address or port already used";return;}
        for(auto f:wan::saved.rules.list)if(j.port&&f.transport()==6&&f.outside==j.port){reason="Port already forwarded";return;}
    }
    if(memcmp(next.mac[j.index],j.address,6))for(auto f:wan::saved.rules.list)
        if(f.slot()==j.index+1){reason="Remove this slot's device forwards in Base Wi-Fi first";return;}
    memcpy(next.mac[j.index],j.address,6);next.port[j.index]=j.port;
    if(prefs.putBytes("roster1",&next,sizeof(next))!=sizeof(next)){reason="Save failed";return;}
    reason="Roster saved. Restarting base.";lanRestart=millis()+1200;
}
void refresh(){
    xSemaphoreTake(snapshotLock,portMAX_DELAY);
    auto& c=caster::cfg;
    int n=snprintf(snapshot,sizeof(snapshot),
       "{\"wifiMax\":%u,\"checkingRate\":%d,\"savedWifi\":%d,\"joining\":%d,\"group\":%d,\"broadcasting\":%d,\"broadcasts\":%lu,\"wired\":%d,\"wifi\":%d,\"seconds\":%lu,\"packets\":%lu,\"notice\":\"%s\","
       "\"caster\":%d,\"listening\":%d,\"mount\":\"%s\",\"user\":\"%s\",\"clients\":%u,\"sent\":%u,\"drops\":%u,"
       "\"uart\":%lu,\"input\":%lu,\"peers\":[",
       wifiMax.load(),int(checkingRate.load()),int(durable.load()),transition.saving,oneCopy,groupActive(),broadcasts,usbLan,int(wifi.load()),wifi&&ticket.seconds&&!due(until)?(until-millis())/1000:0ul,samples,reason,
       bool(c.mount[0]),bool(caster::listener),c.mount,c.user,caster::streams,caster::frames,caster::drops,
       corrections::local.config.baud,corrections::local.frames);
    unsigned primaryTx=ipTx,primaryRx=ipRx;
    for(int i=0;i<extra;i++)if(used(i)){
        primaryTx-=std::min(primaryTx,unsigned(list[i].txCount));
        primaryRx-=std::min(primaryRx,unsigned(list[i].rxCount));
    }
    for(int i=-1;i<extra;i++){
        auto* a=i>=0&&used(i)?&list[i]:nullptr;
        auto* addr=i<0?ROVER:registry.mac[i];
        bool online=i<0?lastOk&&millis()-lastOk<5000:a&&a->fresh();
        n+=snprintf(snapshot+n,sizeof(snapshot)-n,
           "%s{\"mac\":\"%02x%02x%02x%02x%02x%02x\",\"port\":%u,\"up\":%d,\"rssi\":%d,\"route\":%d,\"ack\":%u,\"lost\":%u,\"tx\":%u,\"rx\":%u}",
           i<0?"":",",addr[0],addr[1],addr[2],addr[3],addr[4],addr[5],i<0?dashboardPort:registry.port[i],
           online,i<0?up:a?a->signal:0,i<0?tunnelActive&&corrections::other.tunnel:a&&a->active(),
           i<0?unsigned(corrections::local.acks):a?a->acks:0,i<0?unsigned(corrections::local.drops):a?a->expired:0,
           i<0?primaryTx:a?a->txCount:0,i<0?primaryRx:a?a->rxCount:0);
    }
    strcpy(snapshot+n,"]}");xSemaphoreGive(snapshotLock);
}
void begin(){
    if(!master)return;
    changes=xQueueCreate(2,sizeof(Change));snapshotLock=xSemaphoreCreateMutex();
    configASSERT(changes&&snapshotLock);
    if(!buffers::expanded)return;
    rateTrial.reset(prefs.getUChar("wifiMax",0));wifiMax=rateTrial.saved;
    oneCopy=prefs.getBool("rtcmGroup",true);
    if(prefs.getBytesLength("caster1")==sizeof(caster::cfg))prefs.getBytes("caster1",&caster::cfg,sizeof(caster::cfg));
    if(prefs.getBytesLength("roster1")==sizeof(registry))prefs.getBytes("roster1",&registry,sizeof(registry));
    uint8_t empty[6]{};
    for(int i=0;i<extra;i++)if(memcmp(registry.mac[i],empty,6)){
        if(!list){
            auto* mem=ps_malloc(sizeof(Peer)*extra);
            if(!mem){reason="Roster needs PSRAM";return;}
            list=new(mem)Peer[extra]{};
        }
        list[i].ip=xQueueCreate(24,sizeof(Datagram*));
        if(!list[i].ip||!add(i))reason="Registration failed. Check roster.";
    }
    initGroup();
    if(mask)configure(mode,powerIdx);
    refresh();
}
void tick(){
    static uint32_t refreshAt=0,seek=0;
    wifiTick();
    if(!master){
        // Additional rovers follow the authenticated base after a channel move.
        if(roverNet!=4&&!wifi&&!updating()&&!sw.id&&due(seek)&&millis()>7500&&
            (!lastRx||millis()-lastRx>6500)){
            uint8_t next=CHANNEL%11+1;
            if(retune(next))seek=millis()+2400;
        }else if(roverNet!=4&&lastOk&&millis()-lastOk<3000&&due(seek)){
            if(prefs.getUShort("linkch",6)!=CHANNEL)prefs.putUShort("linkch",CHANNEL);
            seek=millis()+8000;
        }
        return;
    }
    Change j;
    if(xQueueReceive(changes,&j,0))applyChange(j);
    maintain();offerGroup();
    if(due(refreshAt)){refreshAt=millis()+500;refresh();}
}
