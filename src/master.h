bool beginRadioTrial(uint8_t m,uint8_t power,uint16_t ms,bool save,uint32_t id){
#if RANGE_N16R8
    if(fleet::checkingRate||fleet::transition.saving)return false;
    if(fleet::wifi)m=mode; // preserve the last ESP-NOW PHY while Wi-Fi auto-rates
#endif
    prevMode=mode;prevPower=powerIdx;prevInterval=intervalMs;
    if(!configure(m,power)){configure(prevMode,prevPower);return false;}
    trialRequest=id;intervalMs=ms;storeTrial=save;trial=true;misses=0;
    nextPing=millis()+50;attempts=successes=0;status();return true;
}
// Phone requests use the selected ESP-NOW mode. The master remains
// authoritative, including the save action and rollback of unreachable rates.
void remote(const Header &h){
    static uint32_t seen=0;
    if(alternate||stationBusy())return;
    if(h.kind==LED_REQ){
        bool ok=h.id&&h.count==bootId&&h.seq<=1000&&!trial;
        if(ok&&h.id!=seen){
            ok=saveBrightness(h.seq);
            if(ok){seen=h.id;nextPing=millis()+55;status();}
        }
        sendFrame(frame(ACCEPT,h.id,0,ok));return;
    }
    if(h.kind==CH_REQ&&isSecurity(h.seq)){
        if(h.id==seen||!h.id||h.count!=bootId||trial||currentValue(h.seq)==h.seq){
            sendFrame(frame(ACCEPT,h.id,0,0));return;
        }
        seen=h.id;switchPair(h.seq);return;
    }
    if(h.kind==CH_REQ){
        if(h.id==seen||!channelValid(h.seq)||trial||alternate||WiFi.status()==WL_CONNECTED){
            sendFrame(frame(ACCEPT,h.id,0,0));return;
        }
        seen=h.id;
        if(h.seq==CHANNEL){sendFrame(frame(ACCEPT,h.id,0,0));return;}
        switchPair(h.seq);return;
    }
    if(h.kind!=REMOTE_SET && h.kind!=REMOTE_TEST && h.kind!=REMOTE_STOP)return;
    if(h.id==seen){sendFrame(frame(ACCEPT,h.id,0,1));return;}
    bool settings=h.kind==REMOTE_SET;
    uint32_t ms=h.count&65535;
    bool allowed=!trial && ((settings&&ms>=250&&ms<=2000) ||
        (h.kind==REMOTE_TEST&&!correctionsEnabled()&&h.count>=1&&h.count<=60&&h.seq>=1&&h.seq<=MAX_DATA));
    sendFrame(frame(ACCEPT,h.id,0,allowed));
    if(!allowed)return;
    seen=h.id;
    if(settings){
        beginRadioTrial(h.mode,h.power,ms,h.count>>16,h.id);
    }else{
        delay(25);benchmark(h.count,h.seq);
    }
}
// USB-only check for a bench with no third Wi-Fi device. Never runs on boot.
bool inspectPage(const char *path,const char *body=nullptr){
    ProbeSocket c;
    if(!c.secure())return false;
    char request[420];
    int n=snprintf(request,sizeof(request),"%s %s HTTP/1.1\r\nHost: 192.168.4.1\r\nAuthorization: %s\r\nX-RangePair-Device: %s\r\nConnection: close\r\nX-RangePair: 1\r\nContent-Length: %d\r\n\r\n%s",
             body?"POST":"GET",path,dashAuth,management::device,body?int(strlen(body)):0,body?body:"");
    if(n<=0||n>=sizeof(request)||!c.writeAll(request,n))return false;
    char buf[512];
    String header;
    unsigned total=0;
    int split=-1,length=-1;
    while((n=c.readSome(buf,sizeof(buf)))>0){
        total+=n;
        if(split<0){
            header.concat(buf,n);
            split=header.indexOf("\r\n\r\n");
            if(split<0){if(header.length()>2048)return false;continue;}
            if(!header.startsWith("HTTP/1.1 200 "))return false;
            int at=header.indexOf("Content-Length:");
            if(at>=0)length=atoi(header.c_str()+at+15);
        }
        if(length>=0&&total>=split+4+length)break;
    }
    logfUSB("WEB HTTPS %s bytes=%u\n",path,total);
    return split>0&&total>unsigned(split+4);
}
void checkWeb(const char *arg){
    logLineUSB("WEB checking rover hotspot");
    uint32_t until;
    if(joinRover()){
        logfUSB("WEB connected %s channel=%u\n",WiFi.localIP().toString().c_str(),WiFi.channel());
        inspectPage("/");
        inspectPage("/access");
        inspectPage("/layout.css");
        // Deliberately invalid, must never commit a change.
        if(inspectPage("/access","short\nshort"))logLineUSB("WEB ERROR password validation");
        if(arg&&!strcmp(arg,"lr"))inspectPage("/cmd","1 4 1 1000 0");
        else if(arg&&!strcmp(arg,"test"))inspectPage("/cmd","2 2 230 0 0");
        else if(arg&&!strcmp(arg,"walk"))inspectPage("/cmd","3 0 0 0 0");
        else inspectPage("/cmd","6 0 0 0 0");
        for(int i=0;i<3;i++){
            until=millis()+800;
            while(!due(until)){
                Event req;
                if(nextEvent(req,pdMS_TO_TICKS(5)))remote(req.h);
                tickLed();
            }
            heartbeat();delay(100);inspectPage("/state");
        }
        if(arg&&!strcmp(arg,"walk")){inspectPage("/cmd","4 0 0 0 0");delay(150);inspectPage("/walk.csv");}
    }else logfUSB("WEB association failed status=%d\n",WiFi.status());
    WiFi.disconnect(false,false);delay(200);
    esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
    esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
    configure(mode,powerIdx);nextPing=millis();
    logLineUSB("WEB check complete");
}
