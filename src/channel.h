// Channel changes and CCMP changes share a two-phase exchange. Each changes
// one setting and journals only the two possible values until commit is known.
void status();
struct SwitchState {
    uint32_t id=0,at=0,timeout=0,challenge=0;
    uint8_t from=0,to=0;
    bool moved=false,restore=false;
} sw;
uint8_t alternate=0;
uint32_t recoverAt=0;
bool channelValid(unsigned n){return n>=1 && n<=11;}
bool targetValid(unsigned n){return channelValid(n)||isSecurity(n);}
uint8_t currentValue(uint8_t target){return isSecurity(target)?(encrypted?ENC_ON:ENC_OFF):CHANNEL;}
const char* labelFor(uint8_t target){return isSecurity(target)?"ENCRYPTION":"CHANNEL";}
bool retune(uint8_t target){
    if(isSecurity(target)){
        bool on=target==ENC_ON;
        if(on==encrypted)return true;
        esp_now_peer_info_t info{};
        if(esp_now_get_peer(peer,&info)!=ESP_OK)return false;
        info.encrypt=on;
        if(on)memcpy(info.lmk,LMK,sizeof(info.lmk));
        else memset(info.lmk,0,sizeof(info.lmk));
        if(esp_now_mod_peer(&info)!=ESP_OK)return false;
        esp_now_peer_info_t check{};
        if(esp_now_get_peer(peer,&check)!=ESP_OK||check.encrypt!=on){
            logLineUSB("ERROR peer security readback failed, restarting");
            ESP.restart();return false;
        }
        encrypted=on;
        xQueueReset(inbox);
    }else{
        uint8_t actual=0;
        wifi_second_chan_t secondary;
        if(!channelValid(target)||esp_wifi_set_channel(target,WIFI_SECOND_CHAN_NONE)!=ESP_OK ||
           esp_wifi_get_channel(&actual,&secondary)!=ESP_OK || actual!=target)return false;
        CHANNEL=actual;
    }
    return configure(mode,powerIdx);
}
bool remember(uint8_t target,uint8_t fallback=0){
    uint16_t value=target|(fallback<<8);
    const char* key=isSecurity(target)?"pairenc":"linkch";
    return prefs.getUShort(key,0)==value || prefs.putUShort(key,value)==2;
}
void restoreValue(uint8_t target){
    if(!retune(target)){logLineUSB("ERROR restoring link, restarting");ESP.restart();}
}
void resumeRover(bool success){
    bool security=isSecurity(sw.to);
    if(!success)restoreValue(sw.from);
    if(sw.restore&&!hotspot)setHotspot(true,false);
    sw={};switching=false;
    if(security){
        message(success?"Encryption confirmed and saved":"Encryption change cancelled. Previous mode restored.");
        logfUSB("ENCRYPTION %s enc=%s\n",success?"confirmed":"rollback",encName());
    }else{
        message(success?"Channel confirmed and saved":"Move cancelled. Previous channel restored.");
        logfUSB("CHANNEL %s ch=%u\n",success?"confirmed":"rollback",CHANNEL);
    }
}
bool roverChannel(const Header& h) {
    if(h.kind<CH_ARM||h.kind>CH_HERE)return false;
    if(!targetValid(h.seq)||!h.id)return true;
    bool security=isSecurity(h.seq);
    if(h.kind==CH_WHERE){
        if(!sw.id && currentValue(h.seq)==h.seq && configure(h.mode,h.power))
            sendFrame(frame(CH_HERE,h.id,h.seq));
        return true;
    }
    if(h.kind==CH_ARM){
        if(currentValue(h.seq)==h.seq||runUntil||apAt||book->running||
           (sw.id&&(sw.id!=h.id||sw.to!=h.seq))||sw.moved)return true;
        if(mode!=h.mode||powerIdx!=h.power)if(!configure(h.mode,h.power))return true;
        if(!sw.id){
            sw.id=h.id;sw.from=currentValue(h.seq);sw.to=h.seq;sw.timeout=millis()+3200;
            sw.challenge=security?(esp_random()|1):0;
        }
        waiting=false;pending={};switching=true;finishPoint();
        message(security?"Checking encryption on both boards":"Channel agreed. Rejoin Wi-Fi after the move.");
        sendFrame(frame(CH_ARMED,h.id,h.seq,sw.challenge));return true;
    }
    if(sw.id!=h.id||sw.to!=h.seq||h.count!=sw.challenge)return true;
    if(h.kind==CH_GO && !sw.moved){
        if(!sw.at)sw.at=millis()+550;
        sendFrame(frame(CH_GOING,h.id,h.seq,sw.challenge));return true;
    }
    if(!sw.moved||currentValue(h.seq)!=h.seq)return true;
    if(h.kind==CH_PROBE)sendFrame(frame(CH_FOUND,h.id,h.seq,sw.challenge));
    if(h.kind==CH_SAVE){
        if(remember(sw.to)){
            sendFrame(frame(CH_SAVED,h.id,h.seq,sw.challenge));resumeRover(true);
        }else resumeRover(false);
    }
    return true;
}
void channelTick(){
    if(!sw.id)return;
    if(due(sw.timeout)){resumeRover(false);return;}
    if(sw.at && !sw.moved && due(sw.at)){
        sw.restore=hotspot&&!isSecurity(sw.to);
        if(sw.restore && !setHotspot(false,false)){resumeRover(false);return;}
        if(!retune(sw.to)){resumeRover(false);return;}
        sw.moved=true;sw.timeout=millis()+4300;
        logfUSB("%s trial enc=%s ch=%u\n",labelFor(sw.to),encName(),CHANNEL);
    }
}
bool chExchange(Kind kind,Kind response,uint32_t id,uint8_t target,int tries,uint32_t &challenge){
    Event e{};
    while(tries-- > 0)if(exchange(frame(kind,id,target,challenge),response,e,160)){
        if(kind==CH_ARM&&isSecurity(target)){
            if(!e.h.count)continue;
            challenge=e.h.count;
        }
        if(e.h.count==challenge)return true;
    }
    return false;
}
void changeResult(uint8_t target,const char* reason) {
    if(isSecurity(target))logfUSB("ENCRYPTION %s enc=%s\n",reason,encName());
    else logfUSB("CHANNEL %s ch=%u\n",reason,CHANNEL);
    attempts=successes=0;nextPing=millis()+80;status();
}
// During an interrupted commit only authenticated security probes are sent
// in a candidate security mode. Resume normal traffic after matching the rover.
void resolveChannel(){
    if(!alternate || !due(recoverAt))return;
    uint8_t first=currentValue(alternate);
    uint32_t challenge=0;
    for(uint8_t candidate:{first,alternate}){
        if(!retune(candidate))continue;
        if(chExchange(CH_WHERE,CH_HERE,esp_random()|1,candidate,2,challenge)&&remember(candidate)){
            alternate=0;changeResult(candidate,"resolved");return;
        }
    }
    restoreValue(first);recoverAt=millis()+3500;
}
void switchPair(uint8_t target,bool simulateLost=false){
#if RANGE_N16R8
    if(fleet::wifi||(target==ENC_OFF&&fleet::mask)){
        logLineUSB("Stop Wi-Fi comparison or remove additional encrypted rovers first");return;
    }
#endif
    bool security=isSecurity(target);
    if(stationBusy()||!targetValid(target)||trial||alternate||(!security&&WiFi.status()==WL_CONNECTED)){
        logLineUSB("ERROR link unavailable or busy");return;
    }
    uint8_t before=currentValue(target);
    if(target==before){changeResult(target,"already active");return;}
    uint32_t id=esp_random()|1,challenge=0;
    if(security)logfUSB("ENCRYPTION preparing %s -> %s\n",encName(),target==ENC_ON?"on":"off");
    else logfUSB("CHANNEL preparing %u -> %u\n",before,target);
    if(!chExchange(CH_ARM,CH_ARMED,id,target,4,challenge)){
        changeResult(target,"no rover agreement, unchanged");return;
    }
    if(!remember(before,target)){changeResult(target,"storage error, unchanged");return;}
    if(!chExchange(CH_GO,CH_GOING,id,target,2,challenge)){
        remember(before);changeResult(target,"no commit reply, unchanged");return;
    }
    delay(750);
    if(!retune(target)||simulateLost||!chExchange(CH_PROBE,CH_FOUND,id,target,13,challenge)){
        restoreValue(before);remember(before);
        changeResult(target,"rollback, new link not verified");return;
    }
    if(security)bootId=esp_random()|1; // invalidate earlier phone requests
    if(chExchange(CH_SAVE,CH_SAVED,id,target,3,challenge) && remember(target)){
        changeResult(target,"confirmed and saved");return;
    }
    alternate=before;recoverAt=millis()+500;
    changeResult(target,"checking interrupted commit");
}
