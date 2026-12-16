// Only the Arduino loop owns the STA and NVS. The rover holds a request
// until the base acknowledges its transaction or the deadline expires.
#include "channel_choice.h"
#include "forward.h"
namespace wan {
enum Action:uint8_t {Scan=1,Join,Pause,Resume,Forget,Forward};
enum State:uint8_t {Idle,Searching,Joining,Online,Paused,Retry};
enum Result:uint8_t {Ok,Busy,Missing,Failed,Overlap,Storage,WrongChannel,Timeout,Unsupported};
struct Profile {char ssid[33],password[64];uint8_t enabled;forwards::Rules rules;};
struct Request {Action action;Profile profile;uint8_t channel;};
struct Row {char name[33];int8_t signal;uint8_t channel,personal;};
constexpr unsigned maxRows=12,perPage=3;
struct Report {
    uint32_t nonce,ack,scanId,ip;
    char name[33];
    uint8_t state,result,saved,automatic,channel,rows,page,sharing;
    int8_t signal;
    forwards::Rules rules;
    uint8_t active;
    Row items[perPage];
};
static_assert(sizeof(Report)<=214&&sizeof(Request)<=214);
Profile saved{},candidate{};
Report info{};
Row networks[maxRows]{};
Request pending{};
QueueHandle_t requests;
enum Phase {None,Listing,Finding,Preparing,Associating,Returning};
Phase phase=None;
uint32_t requestId=0,retryAt=0,deadline=0,heard=0,sendAt=0,expires=0;
uint32_t nextAttempt=0,backoff=4000,stageEnd=0,baseId=0,receivedPages=0;
unsigned pageNumber=0,burst=0;
bool tryingNew=false,waitRemote=false;
uint8_t targetChannel=0,oldChannel=0,bssid[6]{};
bool searchingAll=false,resumeTunnel=false;
void wipe(void* p,size_t n){volatile uint8_t* b=(volatile uint8_t*)p;while(n--)*b++=0;}
bool personal(wifi_auth_mode_t auth){
    return auth==WIFI_AUTH_WPA_PSK||auth==WIFI_AUTH_WPA2_PSK||auth==WIFI_AUTH_WPA_WPA2_PSK||
           auth==WIFI_AUTH_WPA3_PSK||auth==WIFI_AUTH_WPA2_WPA3_PSK;
}
bool validProfile(const Profile& p){
    return p.ssid[0]&&!p.ssid[32]&&!p.password[63]&&strlen(p.password)>=8&&p.enabled<=1&&p.rules.valid();
}
bool validRequest(const Request& r){
    if(r.action==Forward)return r.channel&&r.channel<=forwards::slots&&r.profile.rules.list[0].valid();
    return r.action>=Scan&&r.action<=Forget&&(r.action!=Join||
           (validProfile(r.profile)&&r.profile.enabled&&channelValid(r.channel)));
}
bool unhex(const char* in,char* out,unsigned max){
    size_t n=strlen(in);
    if(!n||n%2||n>max*2||strspn(in,"0123456789abcdefABCDEF")!=n)return false;
    for(unsigned i=0;i<n;i+=2){
        char hex[]={in[i],in[i+1],0};
        out[i/2]=strtoul(hex,nullptr,16);
        if(!out[i/2])return false;
    }
    return true;
}
// SSID and password are UTF-8 hex on the local text interfaces. Only the
// paired, encrypted ESP-NOW peer receives the binary Join request.
bool queue(const char* text){
#if RANGE_N16R8
    if(roverNet!=4)return false;
#endif
    if(!encrypted||updating()||!text)return false;
    Request r{};
    if(!strcmp(text,"scan"))r.action=Scan;
    else if(!strcmp(text,"pause"))r.action=Pause;
    else if(!strcmp(text,"resume"))r.action=Resume;
    else if(!strcmp(text,"forget"))r.action=Forget;
    else if(!strncmp(text,"forward ",8)){
        if(!forwards::parse(text+8,r.channel,r.profile.rules.list[0]))return false;
        r.action=Forward;
    }
    else if(!strncmp(text,"join ",5)){
        char name[65]={},pass[127]={},channel[3]={},extra;
        r.action=Join;r.profile.enabled=1;
        bool ok=sscanf(text+5,"%2[0-9] %64s %126s %c",channel,name,pass,&extra)==3 &&
            unhex(name,r.profile.ssid,32)&&unhex(pass,r.profile.password,63);
        size_t passLength=strlen(pass);
        wipe(pass,sizeof(pass));
        if(ok&&strlen(text)==7+strlen(channel)+strlen(name)+passLength&&channelValid(atoi(channel)))r.channel=atoi(channel);
    }
    bool ok=validRequest(r)&&xQueueSend(requests,&r,0);
    wipe(&r,sizeof(r));return ok;
}
void restore(){
    esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
    WiFi.setSleep(false);configure(mode,powerIdx);
}
void stopStation(){
    if(phase==Finding||phase==Listing){esp_wifi_scan_stop();WiFi.scanDelete();}
    phase=None;uplink=false;searchingAll=false;
    WiFi.disconnect(false,true);restore();
    wipe(&candidate,sizeof(candidate));tryingNew=false;
}
void schedule(Result why){
    stopStation();
    if(oldChannel&&oldChannel!=CHANNEL&&!alternate){
        phase=Returning;stageEnd=millis()+2500;
    }else oldChannel=0;
    info.result=why;sendAt=millis();
    info.state=saved.enabled?Retry:saved.ssid[0]?Paused:Idle;
    nextAttempt=millis()+backoff;backoff=std::min<uint32_t>(60000u,backoff*2);
}
bool storeProfile(const Profile& p){
    if(!memcmp(&p,&saved,sizeof(saved)))return true;
    if(prefs.putBytes("wan65",&p,sizeof(p))!=sizeof(p))return false;
    saved=p;return true;
}
void startScan(bool list,bool wide=false){
    phase=list?Listing:Finding;stageEnd=millis()+6500;
    if(!list)info.state=Searching;
    // Stay on channel during normal retries. Only widen after a miss.
    searchingAll=list||wide;
    int rc=WiFi.scanNetworks(true,false,true,searchingAll?145:270,searchingAll?0:targetChannel);
    if(rc==WIFI_SCAN_FAILED){
        phase=None;
        if(list){searchingAll=false;info.result=Failed;}
        else schedule(Failed);
    }
}
void beginAttempt(const Profile& p,bool fresh,uint8_t selected=0){
    stopStation();candidate=p;tryingNew=fresh;targetChannel=selected?selected:CHANNEL;
    startScan(false);
}
void apply(const Request& r){
    sendAt=millis();info.result=Ok;
    if(tunnelActive||requestTunnel||probing||switching||updating()||alternate||trial||
       !encrypted||runUntil||phase==Listing||phase==Preparing||phase==Returning||oldChannel||resumeTunnel){info.result=Busy;return;}
    if(r.action==Forget){
        if(prefs.isKey("wan65")&&!prefs.remove("wan65")){info.result=Storage;return;}
        stopStation();wipe(&saved,sizeof(saved));info.state=Idle;logLineUSB("UPLINK forgotten");return;
    }
    if(r.action==Pause){
        Profile p=saved;p.enabled=0;
        bool ok=!p.ssid[0]||storeProfile(p);wipe(&p,sizeof(p));
        if(!ok){info.result=Storage;return;}
        stopStation();info.state=saved.ssid[0]?Paused:Idle;logLineUSB("UPLINK paused");return;
    }
    if(phase!=None){info.result=Busy;return;}
    if(r.action==Forward){
        if(!saved.ssid[0]){info.result=Missing;return;}
        Profile p=saved;
        p.rules.list[r.channel-1]=r.profile.rules.list[0];
#if RANGE_N16R8
        auto rule=r.profile.rules.list[0];
        if((rule.slot()&&!(fleet::mask&(1u<<(rule.slot()-1))))||(rule.transport()==6&&fleet::reserved(rule.outside))){info.result=Failed;return;}
#endif
        if(!p.rules.valid())info.result=Failed;
        else if(!storeProfile(p))info.result=Storage;
        wipe(&p,sizeof(p));return;
    }
    if(r.action==Scan){
        info.rows=0;info.scanId=esp_random()|1;pageNumber=receivedPages=0;
        startScan(true);return;
    }
    backoff=4000;
    if(r.action==Resume){
        if(!saved.ssid[0]){info.result=Missing;return;}
        Profile p=saved;p.enabled=1;
        bool ok=storeProfile(p);wipe(&p,sizeof(p));
        if(!ok){info.result=Storage;return;}
        beginAttempt(saved,false);
    }else if(r.action==Join){
        if(setupAP&&r.channel!=CHANNEL){info.result=WrongChannel;return;}
        if(!strcmp(r.profile.ssid,SSID)||!strcmp(r.profile.ssid,"RangePair-Base")){info.result=Overlap;return;}
        beginAttempt(r.profile,true,r.channel);
    }
}
void finishScan(int n){
    bool listing=phase==Listing;phase=None;
    if(listing)searchingAll=false;
    if(listing){
        info.rows=0;info.result=n<0?Failed:Ok;
        for(int i=0;i<n&&i<255&&info.rows<maxRows;i++){
            String name=WiFi.SSID(i);unsigned ch=WiFi.channel(i);
            if(!name.length()||name.length()>32||name==SSID||name=="RangePair-Base")continue;
            bool duplicate=false;
            for(int j=0;j<info.rows;j++)if(ch==networks[j].channel&&name==networks[j].name)duplicate=true;
            if(duplicate)continue;
            auto& item=networks[info.rows++];item={};
            strlcpy(item.name,name.c_str(),sizeof(item.name));item.channel=ch;
            item.signal=WiFi.RSSI(i);item.personal=personal(WiFi.encryptionType(i));
        }
        WiFi.scanDelete();if(!uplink)restore();
        info.scanId=esp_random()|1;expires=millis()+120000;
        burst=3*((info.rows+perPage-1)/perPage);pageNumber=0;sendAt=millis();
        return;
    }
    ChannelChoice choice{CHANNEL,tryingNew?unsigned(targetChannel):0u};
    for(int i=0;i<n&&i<255;i++){
        if(WiFi.SSID(i)!=candidate.ssid)continue;
        choice.consider(i,WiFi.channel(i),WiFi.RSSI(i),personal(WiFi.encryptionType(i)));
    }
    bool wider=!searchingAll&&!tryingNew&&!setupAP&&n>=0;
    searchingAll=false;
    if(choice.index<0){
        WiFi.scanDelete();restore();
        if(wider){startScan(false,true);return;}
        schedule(choice.unsupported?Unsupported:Missing);return;
    }
    memcpy(bssid,WiFi.BSSID(choice.index),6);
    targetChannel=choice.selected;
    WiFi.scanDelete();restore();
    // Never retune from inside the receive callback or a nested exchange.
    // Drain the existing route before a change, then recreate it after DHCP.
    if(targetChannel!=CHANNEL&&tunnelActive){
        resumeTunnel=true;setTunnelRequest(false);
    }
    phase=Preparing;stageEnd=millis()+13000;
}
bool movePair(uint8_t channel){
    if(setupAP||alternate||trial||updating()||runUntil||probing||!encrypted||
       tunnelActive||requestTunnel||WiFi.status()==WL_CONNECTED)return false;
#if RANGE_N16R8
    // Associated stations follow the base AP. Do not attempt an ESP-NOW
    // channel negotiation while connected by ordinary Wi-Fi.
    if(fleet::wifi){
        if(!retune(channel))return false;
        return remember(channel);
    }
#endif
    switching=true;phase=None;
    switchPair(channel);
    switching=false;
    return CHANNEL==channel&&!alternate;
}
void associate(){
    if(targetChannel!=CHANNEL){
        uint8_t previous=CHANNEL;
        if(!movePair(targetChannel)){schedule(WrongChannel);return;}
        oldChannel=previous;
    }
    WiFi.setAutoReconnect(false);
    WiFi.begin(candidate.ssid,candidate.password,CHANNEL,bssid);
    phase=Associating;info.state=Joining;stageEnd=millis()+11500;sendAt=millis();
}
bool overlaps(){
    uint32_t mask=uint32_t(WiFi.subnetMask()),addr=uint32_t(WiFi.localIP());
    uint32_t common=mask&uint32_t(IPAddress(255,255,255,0));
    for(int i:{4,5
#if RANGE_N16R8
        ,6,7,8,253
#endif
    })if((addr&common)==(uint32_t(IPAddress(192,168,i,0))&common))return true;
    return false;
}
void serviceStation(){
    if(phase==Returning){
        if(WiFi.status()==WL_CONNECTED&&!due(stageEnd))return;
        uint8_t previous=oldChannel;oldChannel=0;phase=None;
        if(!movePair(previous))info.result=WrongChannel;
        return;
    }
    if(phase==Preparing){
        if(requestTunnel||WiFi.status()==WL_CONNECTED){
            if(due(stageEnd))schedule(Busy);
            return;
        }
        associate();return;
    }
    if(resumeTunnel&&phase==None&&!alternate&&!updating()&&!trial&&!runUntil){
        resumeTunnel=false;setTunnelRequest(true);return;
    }
    if(phase==Listing||phase==Finding){
        int n=WiFi.scanComplete();
        if(n==WIFI_SCAN_RUNNING&&!due(stageEnd))return;
        if(n<0)esp_wifi_scan_stop();
        finishScan(n);return;
    }
    if(phase==Associating){
        if(WiFi.status()==WL_CONNECTED&&uint32_t(WiFi.localIP())&&uint32_t(WiFi.subnetMask())){
            if(WiFi.channel()!=CHANNEL||WiFi.SSID()!=candidate.ssid){schedule(WrongChannel);return;}
            if(overlaps()){schedule(Overlap);return;}
            if(tryingNew)candidate.rules=!strcmp(saved.ssid,candidate.ssid)?saved.rules:forwards::Rules{};
            if(tryingNew&&!storeProfile(candidate)){schedule(Storage);return;}
            wipe(&candidate,sizeof(candidate));tryingNew=false;phase=None;uplink=true;oldChannel=0;
            info.state=Online;info.result=Ok;sendAt=millis();backoff=4000;
            esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
            WiFi.setSleep(false);configure(mode,powerIdx);
            logLineUSB("UPLINK ready");return;
        }
        if(due(stageEnd)||targetChannel!=CHANNEL)schedule(Failed);
        return;
    }
    if(uplink){
        if(WiFi.status()!=WL_CONNECTED||WiFi.channel()!=CHANNEL||!uint32_t(WiFi.localIP())||overlaps()){
            schedule(Failed);logLineUSB("UPLINK lost, retry scheduled");
        }
    }else if(saved.enabled&&due(nextAttempt)&&!trial&&!alternate&&!switching&&!probing&&
             !verifyAt&&!updating()&&!runUntil&&encrypted&&!requestTunnel){
        beginAttempt(saved,false);
    }
}
void receive(const Event& e){
    if(!encrypted||updating()||directProbe)return;
    const auto& h=e.h;
    if(master&&h.kind==WAN_REQUEST&&h.id==bootId&&h.count==info.nonce&&
       h.seq&&e.length==sizeof(Request)){
        Request r;memcpy(&r,e.tag,sizeof(r));
        if(validRequest(r)&&h.seq!=info.ack){
            info.nonce=esp_random()|1;info.ack=h.seq;apply(r);
        }
        wipe(&r,sizeof(r));
    }else if(!master&&h.kind==WAN_REPORT&&h.id==lastId&&h.id&&
             e.length>=offsetof(Report,items)&&e.length<=sizeof(Report)){
        Report msg{};memcpy(&msg,e.tag,e.length);
        if(msg.rows>maxRows||msg.page>=maxRows/perPage||msg.name[32]||
           msg.state>Retry||msg.result>Unsupported)return;
        unsigned start=msg.page*perPage;
        if(start>msg.rows)return;
        unsigned num=std::min(perPage,msg.rows-start);
        if(e.length!=offsetof(Report,items)+num*sizeof(Row))return;
        if(baseId!=h.id||msg.scanId!=info.scanId)receivedPages=0;
        for(unsigned j=0;j<num;j++){
            if(msg.items[j].name[32])return;
            networks[start+j]=msg.items[j];
        }
        receivedPages|=1u<<msg.page;
        baseId=h.id;info=msg;heard=millis();
        if(waitRemote&&msg.ack==requestId){waitRemote=false;wipe(&pending,sizeof(pending));}
    }
}
bool fresh(){return master||(encrypted&&baseId&&baseId==lastId&&millis()-heard<6500);}
void begin(){
    requests=xQueueCreate(2,sizeof(Request));configASSERT(requests);
    if(!master)return;
    WiFi.setAutoReconnect(false);info.nonce=esp_random()|1;
    // Older profiles ended immediately after the enabled byte.
    size_t len=prefs.getBytesLength("wan65");
    if(len==sizeof(Profile)||len==offsetof(Profile,rules))prefs.getBytes("wan65",&saved,len);
    if(!validProfile(saved))wipe(&saved,sizeof(saved));
    info.state=saved.enabled?Retry:saved.ssid[0]?Paused:Idle;
    nextAttempt=millis()+2800;
}
void tick(){
    Request r;
    if(!waitRemote&&xQueueReceive(requests,&r,0)){
        if(master)apply(r);
        else{
            pending=r;requestId=esp_random()|1;waitRemote=true;
            retryAt=millis();deadline=millis()+10000;
        }
        wipe(&r,sizeof(r));
    }
    if(!master){
        if(waitRemote&&(due(deadline)||!encrypted||updating())){
            waitRemote=false;wipe(&pending,sizeof(pending));info.result=Timeout;
        }
        if(waitRemote&&fresh()&&due(retryAt)){
            sendFrame(frame(WAN_REQUEST,lastId,requestId,info.nonce),sizeof(pending),&pending);
            retryAt=millis()+700;
        }
        return;
    }
    if(directProbe)return;
    serviceStation();
    if(info.rows&&due(expires)){info.rows=0;burst=0;pageNumber=0;}
    if(!due(sendAt)||!encrypted||updating()||switching||phase==Listing)return;
    info.saved=saved.ssid[0]!=0;info.automatic=saved.enabled;info.channel=CHANNEL;
    info.ip=uplink?uint32_t(WiFi.localIP()):0;info.signal=uplink?WiFi.RSSI():0;
    info.sharing=uplink&&tunnelActive&&shared;
    info.rules=saved.rules;info.active=forwardMask;
    strlcpy(info.name,tryingNew?candidate.ssid:saved.ssid,sizeof(info.name));
    info.page=pageNumber;unsigned first=pageNumber*perPage;
    unsigned n=std::min(perPage,info.rows-first);
    if(n)memcpy(info.items,&networks[first],n*sizeof(Row));
    sendFrame(frame(WAN_REPORT,bootId,accessConfig.generation),offsetof(Report,items)+n*sizeof(Row),&info);
    if((++pageNumber)*perPage>=info.rows)pageNumber=0;
    if(burst)burst--;
    sendAt=millis()+(burst?200:uplink||info.saved||info.rows?1400:2700);
}
void hexName(const char* name,char* buf){
    const char* digits="0123456789abcdef";
    while(*name){uint8_t b=*name++;*buf++=digits[b>>4];*buf++=digits[b&15];}
    *buf=0;
}
void append(char* json,size_t size){
    char name[65];hexName(info.name,name);
    bool live=fresh();
    size_t pos=strlen(json)-1;
    auto add=[&](const char* fmt,auto... values){
        if(pos<size)pos+=snprintf(json+pos,size-pos,fmt,values...);
    };
    add(",\"pfActive\":%u,\"pf\":[",live?info.active:0);
    for(unsigned i=0;live&&i<forwards::slots;i++){
        const auto& f=info.rules.list[i];
        add("%s[%u,%u,%u,%u]",i?",":"",f.proto,f.outside,f.host,f.inside);
    }
    add("%s","]");
    add(",\"setup\":%d,\"wan\":%d,\"wState\":%u,\"wResult\":%u,\"wSaved\":%u,\"wAuto\":%u,\"wRSSI\":%d,"
        "\"wIP\":\"%s\",\"wName\":\"%s\",\"wShare\":%u,\"wPending\":%d,\"wScan\":%u,\"wTotal\":%u,\"wRows\":[",
        setupAP,live,info.state,info.result,info.saved,info.automatic,int(info.signal),
        IPAddress(info.ip).toString().c_str(),name,info.sharing,waitRemote||phase==Listing,info.scanId,info.rows);
    bool comma=false;
    for(unsigned i=0;live&&i<info.rows;i++){
        if(!master&&!(receivedPages&(1u<<(i/perPage))))continue;
        const Row& row=networks[i];hexName(row.name,name);
        add("%s[\"%s\",%u,%d,%u]",comma?",":"",name,row.channel,int(row.signal),row.personal);comma=true;
    }
    add("%s","]}");
}
}
bool stationBusy(){return wan::phase!=wan::None;}
void stationEvent(const Event& e){wan::receive(e);}
void stationJson(char* p,size_t n){wan::append(p,n);}
bool stationQueue(const char* text){return wan::queue(text);}

bool broadScan(){return wan::phase==wan::Listing||(wan::phase==wan::Finding&&(wan::searchingAll||wan::targetChannel!=CHANNEL));}
