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
        prevMode=mode;prevPower=powerIdx;prevInterval=intervalMs;
        if(!configure(h.mode,h.power)){configure(prevMode,prevPower);return;}
        intervalMs=ms;storeTrial=h.count>>16;trial=true;misses=0;
        nextPing=millis()+50;attempts=successes=0;status();
    }else{
        delay(25);benchmark(h.count,h.seq);
    }
}
// USB-only check for a bench with no third Wi-Fi device. Never runs on boot.
bool inspectPage(const char *path,const char *body=nullptr){
    WiFiClient c;
    c.setTimeout(1500);
    if(!c.connect(IPAddress(192,168,4,1),80,1800)){logLineUSB("WEB TCP failed");return false;}
    c.printf("%s %s HTTP/1.1\r\nHost: 192.168.4.1\r\nConnection: close\r\nX-RangePair: 1\r\nContent-Length: %d\r\n\r\n%s",
             body?"POST":"GET",path,body?int(strlen(body)):0,body?body:"");
    String top=c.readStringUntil('\n');top.trim();
    int len=0;
    while(c.connected()||c.available()){
        String header=c.readStringUntil('\n');header.trim();
        if(!header.length())break;
        if(header.startsWith("Content-Length:"))len=header.substring(15).toInt();
    }
    char buf[400];int n=0;
    uint32_t stop=millis()+3500;
    while(!due(stop)&&(c.connected()||c.available())&&(!len||n<len)){
        int avail=c.available();
        if(!avail){delay(1);continue;}
        int k=c.read((uint8_t*)buf,std::min(avail,399));if(k<=0)break;
        buf[k]=0;
        if(!n && !strcmp(path,"/state"))logfUSB("WEB JSON %.350s\n",buf);
        n+=k;
    }
    c.stop();logfUSB("WEB %s %s bytes=%d/%d\n",path,top.c_str(),n,len);
    return top.indexOf("200")>=0&&n>0&&(!len||n==len);
}
void checkWeb(const char *arg){
    logLineUSB("WEB checking rover hotspot");
    WiFi.setAutoReconnect(false);
    WiFi.begin(SSID,PASS,CHANNEL);
    uint32_t until=millis()+8500;
    while(WiFi.status()!=WL_CONNECTED&&!due(until)){delay(20);tickLed();}
    if(WiFi.status()==WL_CONNECTED){
        logfUSB("WEB connected %s channel=%u\n",WiFi.localIP().toString().c_str(),WiFi.channel());
        inspectPage("/");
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
