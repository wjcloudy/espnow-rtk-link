// Runs in the Arduino loop. HTTP only exchanges copies via FreeRTOS.
#include "rtcm.h"

namespace corrections {
constexpr unsigned fragment=212, maxAge=1500;
constexpr uart_port_t port=gpsPort;
struct Settings {
    uint32_t baud,limit,roverBaud;
    static bool supported(uint32_t speed){
        for(auto b:{9600u,19200u,38400u,57600u,115200u,230400u,460800u,500000u,921600u,1000000u})
            if(b==speed)return true;
        return false;
    }
    bool valid()const{
        return ((!baud&&!roverBaud)||(supported(baud)&&supported(roverBaud)))&&limit<=2000;
    }
    bool operator==(Settings b)const{return baud==b.baud&&limit==b.limit&&roverBaud==b.roverBaud;}
};
struct Stats {
    Settings config;
    uint32_t frames,bytes,bad,drops,type,sims,acks,rtt,queued,rate,retries,errors,simLeft;
    int32_t sats,rssi;
    uint32_t ap,clients,tunnel,raw,serialFrames,tcpFrames,tcpLoss,host,gps,output,connected;
};
static_assert(sizeof(Stats)<=214);
Stats local{},other{};
struct Frame {
    uint32_t born,number;
    uint16_t len,pos;
    bool sim;
#if RANGE_N16R8
    bool group;
#endif
    uint8_t tries,data[maxRtcm];
};
#if RANGE_N16R8
Frame* fifo=nullptr;
#else
Frame fifo[8]{};
#endif
unsigned first=0,count=0;
uint32_t serialNo=0,ackSeq[16]{},ackStart[16]{},lastOut=0,lastData=0,remoteAt=0;
uint32_t announce=0,remoteBoot=0,nextSim=0,rateAt=0,rateBytes=0,deadline=0,rtkRetry=0;
bool uartReady=false,applied=false,waitingForConfig=false,timedOut=false,rtkLive=false;
Decoder parser;
Settings requested{};
QueueHandle_t commands;
SemaphoreHandle_t rtkLock;
// Reuse the previously unused RT_INFO sequence field. Old peers send zero.
uint32_t peerPorts=0;
bool hasLights=false,hasOverlay=false;
uint32_t ports(){
    // Two reserved low-byte bits carry independent host and UART activity.
    if(uartSeenAt&&millis()-uartSeenAt>=10000)uartSeenAt=0;
    return (UsbLan::hostDetected()?4:0)|(uartSeenAt?16:0)|(buffers::radioSlots()<<24)|0x68|(RANGE_USB_NCM?0x80:0)|(gpsRx<<8)|(gpsTx<<16)|(usbLan?(UsbLan::mounted()?2:1):0);
}
char rtkJson[3920]="{}";
bool linked(){return encrypted&&remoteBoot&&millis()-remoteAt<4200;}
bool ready(){return linked() && local.config==other.config && applied;}
#include "gps_io.h"
#include "receiver.h"
void discard(){
    local.drops+=count;count=first=parser.used=0;
}
bool configureUart(Settings conf,bool save){
    if(!conf.valid())return false;
    if(applied && conf==local.config)return true;
    lights::gga={};lights::data=false;lights::msm=-1;
    if(listenUntil)releaseGps();
    if(uartReady){uart_driver_delete(port);uartReady=false;gpio_reset_pin(gpio_num_t(gpsRx));gpio_reset_pin(gpio_num_t(gpsTx));}
    discard();uartDrops+=backlog;local.drops+=backlog;backlog=0;applied=false;
    if(conf.baud){
        uart_config_t cfg{};
        cfg.baud_rate=master?conf.baud:conf.roverBaud;cfg.data_bits=UART_DATA_8_BITS;cfg.parity=UART_PARITY_DISABLE;
        cfg.stop_bits=UART_STOP_BITS_1;cfg.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;cfg.source_clk=UART_SCLK_DEFAULT;
        if(uart_param_config(port,&cfg)!=ESP_OK||
           uart_set_pin(port,master?UART_PIN_NO_CHANGE:gpsTx,gpsRx,
                        UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK||
           uart_driver_install(port,(master||buffers::expanded)?16384:4096,4096,0,nullptr,0)!=ESP_OK){
            local.errors++;return false;
        }
        uartReady=true;
        gpio_set_pull_mode(gpio_num_t(gpsRx),GPIO_PULLUP_ONLY);
    }
    if(save&&prefs.putBytes("rtk", &conf,sizeof(conf))!=sizeof(conf)){
        lights::gga={};lights::data=false;lights::msm=-1;
    if(listenUntil)releaseGps();
    if(uartReady){uart_driver_delete(port);uartReady=false;gpio_reset_pin(gpio_num_t(gpsRx));gpio_reset_pin(gpio_num_t(gpsTx));}
        local.errors++;return false;
    }
    local.config=conf;applied=true;announce=millis();return true;
}
void record(const uint8_t* p,unsigned n){
    local.frames++;local.bytes+=n;local.type=messageType(p);
    local.sats=msmSatellites(p,n);lastData=millis();
    lights::data=true;lights::dataAt=lastData;
    if(local.sats>=0){lights::msm=local.sats;lights::msmAt=lastData;}
}
void enqueue(const uint8_t* p,unsigned n,bool sim){
#if RANGE_N16R8
    if(!sim)caster::publish(p,n);
    if(++serialNo==0){fleet::rotateGroup();serialNo=1;}
    bool group=fleet::groupActive();
    fleet::distribute(p,n,sim,serialNo,group);
#endif
    if(sim)local.sims++;
    else {record(p,n);local.simLeft=0;}
    if(!ready()){local.drops++;return;}
    const unsigned depth=buffers::radioSlots();
    if(count==depth){first=(first+1)%depth;count--;local.drops++;}
    Frame& f=fifo[(first+count++)%depth];
#if RANGE_N16R8
    f.group=group;f.number=serialNo;
#else
    f.number=++serialNo;
#endif
    f.born=millis();f.len=n;f.sim=sim;f.pos=f.tries=0;
    memcpy(f.data,p,n);
}
bool sendSlice(){
    if(!count)return false;
    Frame& f=fifo[first];
    uint32_t age=millis()-f.born;
    if(ready() && age<=maxAge){
        unsigned n=std::min(fragment,unsigned(f.len-f.pos));
        uint8_t buf[fragment+2];
        buf[0]=age;buf[1]=age>>8;
        memcpy(buf+2,f.data+f.pos,n);
        auto header=frame(f.sim?RT_SIM:RT_CORRECTION,bootId,f.number,(uint32_t(f.pos)<<16)|f.len);
#if RANGE_N16R8
        const bool sent=f.group?fleet::groupSend(header,n+2,buf):sendFrame(header,n+2,buf);
        if(f.group&&!sent)f.tries=3;
#else
        const bool sent=sendFrame(header,n+2,buf);
#endif
        if(sent){
            f.pos+=n;f.tries=0;
            if(f.pos<f.len)return true;
            ackSeq[f.number%16]=f.number;ackStart[f.number%16]=f.born;
        }else if(++f.tries<3){local.retries++;return true;}
        else local.drops++;
    }else local.drops++;
    first=(first+1)%buffers::radioSlots();count--;return true;
}
void receiveSlice(const Event& e){
    const auto& h=e.h;
    if(!ready()||h.id!=lastId||e.length<3||h.id!=remoteBoot)return;
    bool sim=h.kind==RT_SIM;
    if(!sim&&(!uartReady||!rtkLive))return;
    unsigned offset=h.count>>16,total=h.count&65535,n=e.length-2;
    unsigned age=e.tag[0]+256u*e.tag[1];
    if(total<8||total>maxRtcm||offset+n>total||age>maxAge)return;
    if(lastOut && int32_t(h.seq-lastOut)<=0)return;
    Frame& f=fifo[0]; // Receiver uses a single assembly buffer.
    if(!offset && (!count || h.seq!=f.number)){
        if(count)local.drops++;
        count=1;f.pos=0;f.len=total;f.number=h.seq;f.born=millis()-age;f.sim=sim;
    }
    if(!count||f.number!=h.seq||f.len!=total||offset!=f.pos||f.sim!=sim)return;
    memcpy(f.data+offset,e.tag+2,n);f.pos+=n;
    if(f.pos<total)return;
    count=0;lastOut=h.seq;
    if(millis()-f.born>maxAge){local.drops++;return;}
    if(!validRtcm(f.data,total)){local.bad++;return;}
    if(sim)local.sims++;
    else {
        publish(f);
        record(f.data,total);
    }
    sendFrame(frame(RT_ACK,h.id,h.seq));
}
void receive(const Event& e){
    if(!encrypted||updating()||switching||directProbe||runUntil)return;
    const auto& h=e.h;
#if RANGE_N16R8
    // A small, authenticated control frame for rover-owned operations. Bind it
    // to both boots and reject stale sequences, even during a retry.
    if(!master&&h.kind==ROVER_CONTROL&&linked()&&h.id==bootId&&h.count==remoteBoot&&e.length==sizeof(Job)){
        static uint32_t session=0,seen=0;
        if(session!=remoteBoot){session=remoteBoot;seen=0;}
        if(!h.seq||h.seq<=seen)return;
        seen=h.seq;
        Job j;memcpy(&j,e.tag,sizeof(j));
        if(j.op==14&&j.a>=0&&j.a<=2){
            unsigned out=j.a;xQueueSend(outputCommands,&out,0);
        }else if(j.op==6||j.op==7||j.op==11||j.op==12){
            char buf[48];snprintf(buf,sizeof(buf),"%d %d %d 0 0",j.op,j.a,j.b);queueJob(buf);
        }
        return;
    }
#endif
    if(h.kind==GPS_JOB&&e.length==sizeof(GpsRequest)&&h.id==bootId&&h.count==remoteBoot&&linked()){
        GpsRequest q;memcpy(&q,e.tag,sizeof(q));if(q.token==h.seq)executeGps(q);return;
    }
    if(h.kind==RT_INFO&&(e.length==sizeof(Stats)||e.length==sizeof(Telemetry)||e.length==sizeof(Extended)||e.length==sizeof(Enhanced))&&h.id&&
       (master?h.count==bootId:h.id==lastId)){
        Stats in;memcpy(&in,e.tag,sizeof(in));
        if(!in.config.valid())return;
        if(remoteBoot!=h.id){discard();lastOut=0;remoteBoot=h.id;announce=millis();}
        peerGps={};
        hasOverlay=e.length==sizeof(Enhanced);
        if(hasOverlay)memcpy(&lights::remoteOverlay,e.tag+sizeof(Extended),sizeof(lights::remoteOverlay));
        if(e.length>=sizeof(Extended))memcpy(&lights::remote,e.tag+sizeof(Telemetry),sizeof(lights::remote));
        if(e.length>=sizeof(Telemetry)){
            memcpy(&peerGps,e.tag+sizeof(Stats),sizeof(peerGps));
            peerGps.reply[sizeof(peerGps.reply)-1]=0;
            for(char& ch:peerGps.reply)if(ch&&(ch<32||ch>126||ch=='"'||ch=='\\'))ch='?';
        }
        peerVerified=true;
        remoteAt=millis();other=in;peerPorts=h.seq;hasLights=e.length>=sizeof(Extended);local.rssi=e.signal;
        if(!master){
            if(configureUart(in.config,true)&&waitingForConfig&&requested==local.config)waitingForConfig=false;
        }
    }else if(master&&h.kind==RT_SET&&h.id==bootId&&e.length==sizeof(Settings)&&
             h.count==remoteBoot&&linked()){
        Settings conf;memcpy(&conf,e.tag,sizeof(conf));
        if(configureUart(conf,true))announce=millis();
    }else if(master&&h.kind==RT_ACK&&h.id==bootId&&h.seq&&ackSeq[h.seq%16]==h.seq){
        local.acks++;local.rtt=millis()-ackStart[h.seq%16];ackSeq[h.seq%16]=0;
    }else if(!master&&(h.kind==RT_CORRECTION||h.kind==RT_SIM))receiveSlice(e);
}
void refresh(){
    const Stats& a=master?local:other;
    const Stats& b=master?other:local;
    xSemaphoreTake(rtkLock,portMAX_DELAY);
    snprintf(rtkJson,sizeof(rtkJson),
     "{\"baud\":%u,\"roverBaud\":%u,\"limit\":%u,\"paired\":%d,\"sync\":%d,\"pending\":%d,\"expired\":%d,"
     "\"enc\":%d,\"tunnel\":%d,\"logging\":%d,\"mode\":\"%s\",\"ch\":%u,\"age\":%ld,"
     "\"input\":%u,\"output\":%u,\"inBps\":%u,\"outBps\":%u,\"bytes\":%u,"
     "\"bad\":%u,\"drop\":%u,\"type\":%u,\"sats\":%d,\"queue\":%u,\"retries\":%u,"
     "\"acks\":%u,\"rtt\":%u,\"testIn\":%u,\"testOut\":%u,\"left\":%u,"
     "\"errors\":%u,\"ipTx\":%u,\"ipRx\":%u,\"ipDrop\":%u}",
     local.config.baud,local.config.roverBaud,local.config.limit,linked(),ready(),waitingForConfig,timedOut,
     encrypted,tunnelActive,book&&book->running,
#if RANGE_N16R8
     fleet::wifi?(fleet::wifiMax==11?"Wi-Fi ≤11M":fleet::wifiMax==54?"Wi-Fi ≤54M":"Wi-Fi auto"):
#endif
     modes[mode].name,CHANNEL,local.frames?long(millis()-lastData):-1L,
     a.frames,b.frames,a.rate,b.rate,b.bytes,a.bad+b.bad,a.drops+b.drops,b.type,b.sats,a.queued,
     a.retries,a.acks,a.rtt,a.sims,b.sims,a.simLeft,a.errors+b.errors,ipTx.load(),ipRx.load(),ipDrops.load());
    size_t n=strlen(rtkJson)-1;
    snprintf(rtkJson+n,sizeof(rtkJson)-n,
        ",\"io\":%u,\"tcp\":%d,\"netFrames\":%u,\"netDrop\":%u,\"uartFrames\":%u,\"uartQueue\":%u,\"uartDrop\":%u,\"hostBytes\":%u,\"gpsBytes\":%u}",
        b.output,b.connected,b.tcpFrames,b.tcpLoss,b.serialFrames,b.queued,b.retries,b.host,b.gps);
    n=strlen(rtkJson)-1;
    snprintf(rtkJson+n,sizeof(rtkJson)-n,
        ",\"baseAP\":%u,\"roverAP\":%u,\"baseClients\":%u,\"roverClients\":%u,"
        "\"baseIP\":%u,\"roverIP\":%u,\"baseRSSI\":%d,\"roverRSSI\":%d,\"raw\":%u,\"sim\":%u}",
        a.ap,b.ap,a.clients,b.clients,a.tunnel,b.tunnel,a.rssi,b.rssi,a.raw,a.simLeft);
    uint32_t remote=linked()?peerPorts:0;
    uint32_t base=master?ports():remote,rover=master?remote:ports();
    n=strlen(rtkJson)-1;
    snprintf(rtkJson+n,sizeof(rtkJson)-n,
        ",\"presets\":%u,\"radioSlots\":%u,\"baseUsb\":%u,\"roverUsb\":%u,\"baseRx\":%u,\"roverRx\":%u,\"roverTx\":%u,\"baseNative\":%u,\"roverNative\":%u,\"baseHost\":%u,\"roverHost\":%u,\"baseUart\":%u,\"roverUart\":%u,\"lamp\":%u,\"localLamp\":%u,\"factoryAccess\":%u}",
        ((base>>5)&1)|((rover>>4)&2),(base>>24)?(base>>24):8u,base&3,rover&3,(base>>8)&255,(rover>>8)&255,(rover>>16)&255,(base>>7)&1,(rover>>7)&1,
        (base>>2)&1,(rover>>2)&1,(base>>4)&1,(rover>>4)&1,
#if RANGE_N16R8
        unsigned(master?roverStatus.level:brightness),unsigned(master?roverStatus.independent:localLamp),
#else
        unsigned(brightness),unsigned(localLamp),
#endif
        (!master||RANGE_N16R8)&&!accessConfig.generation&&!strcmp(PASS,setupWifi)?1u:0u);
    // Both pages draw base-to-rover first.
#if RANGE_N16R8
    n=strlen(rtkJson)-1;
    snprintf(rtkJson+n,sizeof(rtkJson)-n,",\"routeFlags\":%u,\"subnet\":%u,\"wifiLink\":%u,\"wifiMax\":%u}",routeFlags.load(),unsigned(roverNet),unsigned(fleet::wifi.load()),fleet::wifiMax.load());
    if(master){
        n=strlen(rtkJson)-1;
        snprintf(rtkJson+n,sizeof(rtkJson)-n,",\"isBase\":1,\"forward\":%u}",dashboardPort);
    }
    {
#else
    if(!master){
#endif
        n=strlen(rtkJson)-1;
        snprintf(rtkJson+n,sizeof(rtkJson)-n,
          ",\"air\":[%u,%u,%u,%u,%u,%u,%u]}",
          unsigned(bootId),unsigned(millis()),unsigned(master?radioDelivered:radioReceived.load()),unsigned(master?radioReceived.load():radioDelivered),
          unsigned(successes),unsigned(attempts+lost),lastOk&&millis()-lastOk<5000?unsigned(rtt):0u);
    }
    appendGps(rtkJson,sizeof(rtkJson));
    stationJson(rtkJson,sizeof(rtkJson));
    xSemaphoreGive(rtkLock);
}
void request(Settings conf){
    timedOut=false;
    if(master){if(!configureUart(conf,true))timedOut=true;}
    else {waitingForConfig=true;requested=conf;deadline=millis()+8000;rtkRetry=millis();}
}
bool parse(const char* b,const char* k,const char* rb,Settings& out){
    if(!b||!k||!*b||!*k||strlen(b)>7||strlen(k)>4||strspn(b,"0123456789")!=strlen(b)||
       strspn(k,"0123456789")!=strlen(k))return false;
    if(!rb)rb=b;
    if(!*rb||strlen(rb)>7||strspn(rb,"0123456789")!=strlen(rb))return false;
    out={uint32_t(atoi(b)),uint32_t(atoi(k)),uint32_t(atoi(rb))};
    return out.valid();
}
bool sentSlice=false;
void tick(){
    uint32_t now=millis();
    rtkLive=encrypted&&!updating()&&!switching&&!directProbe&&!broadScan()&&!runUntil;
    Settings conf;
    if(xQueueReceive(commands,&conf,0))request(conf);
    if(waitingForConfig&&due(deadline)){waitingForConfig=false;timedOut=true;}
    if(!rtkLive){
#if RANGE_N16R8
        auto partial=parser.used;
#endif
        discard();remoteBoot=0;local.simLeft=0;
#if RANGE_N16R8
        if(master&&caster::listener)parser.used=partial;
#endif
    }
    gpsTick();
    if(master&&uartReady){
        uint8_t buf[1536];
        int n=uart_read_bytes(port,buf,sizeof(buf),0);
        if(n>0){
            local.raw+=n;readReply(buf,n);
            for(int i=0;i<n;i++)lights::gga.feed(buf[i],now);
        }
#if RANGE_N16R8
        if(rtkLive||caster::listener)for(int i=0;i<n;i++)parser.feed(buf[i],now,[](const uint8_t* p,unsigned n){
            if(rtkLive)enqueue(p,n,false);
            else {record(p,n);caster::publish(p,n);}
        });
#else
        if(rtkLive)for(int i=0;i<n;i++)parser.feed(buf[i],now,[](const uint8_t* p,unsigned n){enqueue(p,n,false);});
#endif
        local.bad=parser.bad;
    }
    if(master&&local.simLeft&&due(nextSim)){
        uint8_t buf[maxRtcm];
        unsigned len=local.simLeft%2?maxRtcm:188;
        makeSimulation(buf,len);
        // Do not splice synthetic bytes into a partial frame on the live UART.
        if(validRtcm(buf,len))enqueue(buf,len,true);
        else local.errors++;
        local.simLeft--;nextSim=now+500;
    }
    if(!master&&count&&millis()-fifo[0].born>maxAge){count=0;local.drops++;}
    if(!master)serviceGps();
    sentSlice=master&&rtkLive&&
#if RANGE_N16R8
        (fleet::mask?fleet::transmitCorrection():sendSlice());
#else
        sendSlice();
#endif
    if(now-rateAt>=1000){
        local.rate=uint64_t(local.bytes-rateBytes)*1000/(now-rateAt);rateAt=now;rateBytes=local.bytes;
    }
    local.queued=count;
    if(!master){
        // Report the UART backlog and losses in the rover's unused
        // queue and retry fields without changing the peer packet size.
        local.queued=backlog;local.retries=uartDrops;
        local.serialFrames=uartFrames;local.tcpFrames=netFrames;local.tcpLoss=netDrops;
        local.host=hostBytes;local.gps=gpsBytes;local.output=ioMode;local.connected=bool(subscriber);
    }
    if(rtkLive&&due(announce)&&(master||lastId)){
        local.ap=master?(apMaster||setupAP):hotspot;
        local.clients=local.ap?WiFi.softAPgetStationNum():0;local.tunnel=tunnelActive;
        if(applied){
            // Negotiate the extended report via a spare ports bit so v6.13 peers
            // keep their original packet length during a rolling upgrade.
            Enhanced packet{{{local,gps},lights::report()},lights::overlay};
            sendFrame(frame(RT_INFO,bootId,ports(),master?0:lastId),
                !linked()||!(peerPorts&0x40)?sizeof(Telemetry):(peerPorts&8)?sizeof(packet):sizeof(Extended),&packet);
        }
        announce=millis()+(master?1000:1100);
    }
    if(rtkLive&&waitingForConfig&&linked()&&due(rtkRetry)){
        sendFrame(frame(RT_SET,lastId,0,bootId),sizeof(requested),&requested);
        rtkRetry=millis()+600;
    }
    static uint32_t refreshAt=0;
    if(due(refreshAt)){refresh();refreshAt=millis()+250;}
}
}
void correctionEvent(const Event& e){corrections::receive(e);}
void rtkBegin(){
    using namespace corrections;
#if RANGE_N16R8
    if(psramFound()){
        // The base and rover use this storage in task context only.
        void* storage=ps_calloc(24,sizeof(Frame));
        if(storage){
            fifo=new(storage) Frame[24]{};
            buffers::expanded=true;
        }
    }
    if(!fifo)fifo=new Frame[8]{};
    logfUSB("RAM psram=%u expanded=%d radio=%u uart=%u ip=%u\n",
        ESP.getPsramSize(),int(buffers::expanded),buffers::radioSlots(),
        buffers::gpsSlots(),buffers::ipSlots());
#endif
    initGps();
    outputCommands=xQueueCreate(2,sizeof(unsigned));
    if(!master)ioMode=prefs.getUChar("rtkOut",1)==0?0:1;
    commands=xQueueCreate(2,sizeof(Settings));rtkLock=xSemaphoreCreateMutex();
    configASSERT(commands&&rtkLock&&outputCommands);
    if(!codecTest()){logLineUSB("RTK codec failure");abort();}
    logLineUSB("RTK CRC, resync, length and MSM checks passed");
    Settings saved{};
    if(prefs.getBytesLength("rtk")==sizeof(saved))prefs.getBytes("rtk",&saved,sizeof(saved));
    local.sats=other.sats=-1;
    configureUart(saved.valid()?saved:Settings{},false);
    refresh();
}
void rtkTick(){corrections::tick();}
bool correctionsEnabled(){return corrections::uartReady||corrections::local.simLeft;}
bool ipAllowed(){
    static uint32_t next=0;
    static unsigned consecutive=0;
    if(corrections::sentSlice&&++consecutive<4)return false;
    consecutive=0;
    unsigned limit=corrections::local.config.limit;
    if(!limit)return true;
    if(!due(next))return false;
    if(!outgoing&&!uxQueueMessagesWaiting(ipQueue)
#if RANGE_N16R8
       &&!fleet::queuedIP()
#endif
    )return false;
    next=millis()+(SLICE*8+limit-1)/limit;
    return true;
}
void rtkCommand(char* op,char* b,char* k){
    using namespace corrections;
    if(!op){refresh();logfUSB("RTK %s\n",rtkJson);return;}
    Settings conf;
#if RANGE_N16R8
    if(master&&!strcmp(op,"output")&&b&&strlen(b)==1&&b[0]>='0'&&b[0]<='1'){
        Job j{14,b[0]-'0',0,0,0};
        logLineUSB(!setupAP&&jobs&&linked()&&xQueueSend(jobs,&j,0)?"RP OK":"RP ERROR");return;
    }
#endif
    if(!master&&!strcmp(op,"output")&&b&&strlen(b)==1&&b[0]>='0'&&b[0]<='1'){
        setOutput(b[0]-'0');logLineUSB("RP OK");return;
    }
    if(!strcmp(op,"set")&&parse(b,k,strtok(nullptr," \t"),conf)&&encrypted&&!updating()){
        request(conf);logLineUSB(timedOut?"RP ERROR":"RP OK");return;
    }
    if(!strcmp(op,"test")&&master&&ready()&&b&&strlen(b)<=3&&strspn(b,"0123456789")==strlen(b)&&
       atoi(b)<=120&&!local.config.baud&&!updating()){
        local.simLeft=atoi(b);nextSim=millis();logLineUSB("RTK simulation armed, no UART output");return;
    }
    logLineUSB("RP ERROR");
}
esp_err_t correctionPage(httpd_req_t* r){
    responseHeaders(r,"text/html; charset=utf-8");
    httpd_resp_set_hdr(r,"Content-Encoding","gzip");
#if RANGE_N16R8
    if(master&&!setupAP)return httpd_resp_send(r,(const char*)baseRtkPage,sizeof(baseRtkPage));
#endif
    return httpd_resp_send(r,(const char*)rtkPage,sizeof(rtkPage));
}
esp_err_t correctionGet(httpd_req_t* r){
    using namespace corrections;
    char copy[sizeof(rtkJson)];
    xSemaphoreTake(rtkLock,portMAX_DELAY);memcpy(copy,rtkJson,sizeof(copy));xSemaphoreGive(rtkLock);
    responseHeaders(r,"application/json");
#if RANGE_N16R8
    size_t used=strlen(copy);
    uint32_t net=ntohl(management::socketIP(httpd_req_to_sockfd(r),true))>>8;
    if(used>1&&copy[used-1]=='}'&&used+18<sizeof(copy))
        snprintf(copy+used-1,sizeof(copy)-used+1,",\"viaPeer\":%u}",unsigned(master?fieldNet(net):net!=(0xc0a800u+roverNet)));
#endif
    return httpd_resp_sendstr(r,copy);
}
esp_err_t correctionPost(httpd_req_t* r){
    using namespace corrections;
    char hdr[8],buf[216]={};
    if(!encrypted||updating()||httpd_req_get_hdr_value_str(r,"X-RangePair",hdr,sizeof(hdr))!=ESP_OK||
       strcmp(hdr,"1")||!r->content_len||r->content_len>=sizeof(buf))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check encryption or request");
    for(int n=0;n<int(r->content_len);){
        int len=httpd_req_recv(r,buf+n,r->content_len-n);
        if(len<=0)return ESP_FAIL;
        n+=len;
    }
    if(management::cleartext(r)&&!strncmp(buf,"wifi join",9))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Open HTTPS for Wi-Fi passwords");
    if(!strncmp(buf,"gp ",3)&&strlen(buf)==r->content_len){
        if(!gpsQueue(buf+3))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Receiver command rejected");
        return httpd_resp_sendstr(r,"Queued");
    }
#if RANGE_N16R8
    if(master&&!setupAP){
        if(!strncmp(buf,"wifi ",5)){
            if(strlen(buf)==r->content_len&&stationQueue(buf+5))return httpd_resp_sendstr(r,"Queued");
            return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check Wi-Fi settings");
        }
    }else
#endif
    if(master||!strncmp(buf,"wifi ",5)){
        // Limit Wi-Fi configuration to the local setup or rover network.
        sockaddr_storage peerAddr{};socklen_t peerLen=sizeof(peerAddr);
        char host[32]={};
        if(getpeername(httpd_req_to_sockfd(r),(sockaddr*)&peerAddr,&peerLen)!=0||
           httpd_req_get_hdr_value_str(r,"Host",host,sizeof(host))!=ESP_OK||
           (strcmp(host,master?"192.168.5.1":"192.168.4.1")&&strcmp(host,master?"192.168.5.1:443":"192.168.4.1:443")))
            return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Open 192.168.4.1");
        const uint8_t* ip=nullptr;
        if(peerAddr.ss_family==AF_INET)ip=(const uint8_t*)&((sockaddr_in*)&peerAddr)->sin_addr;
#if LWIP_IPV6
        if(peerAddr.ss_family==AF_INET6){
            auto* addr=&((sockaddr_in6*)&peerAddr)->sin6_addr;
            if(IN6_IS_ADDR_V4MAPPED(addr))ip=addr->s6_addr+12;
        }
#endif
        if(!ip||ip[0]!=192||ip[1]!=168||ip[2]!=(master?5:roverNet))
            return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Use the local network");
        if(master&&setupAP){
            if(!strcmp(buf,"finish")){
                setupJob=-1;return httpd_resp_sendstr(r,"Rebooting");
            }
            if(!strncmp(buf,"localch ",8)&&strlen(buf)<=10&&strspn(buf+8,"0123456789")==strlen(buf+8)&&
               channelValid(atoi(buf+8))&&!uplink){
                setupJob=atoi(buf+8);return httpd_resp_sendstr(r,"Rebooting");
            }
        }
        bool ok=!strncmp(buf,"wifi ",5)&&strlen(buf)==r->content_len&&stationQueue(buf+5);
        memset(buf,0,sizeof(buf));
        if(!ok)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check Wi-Fi settings");
        return httpd_resp_sendstr(r,"Queued");
    }
    if(!strncmp(buf,"output ",7)&&strlen(buf)==8&&buf[7]>='0'&&buf[7]<='2'){
        unsigned output=buf[7]-'0';
#if RANGE_N16R8
        if(master){
            Job j{14,int(output),0,0,0};
            if(jobs&&linked()&&xQueueSend(jobs,&j,0))return httpd_resp_sendstr(r,"Queued");
            return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Rover unavailable");
        }
#endif
        if(xQueueSend(outputCommands,&output,0))return httpd_resp_sendstr(r,"Queued");
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Busy");
    }
    Settings conf;
    char* p=strchr(buf,' ');
    if(p)*p++=0;
    char* rb=p?strchr(p,' '):nullptr;
    if(rb)*rb++=0;
    if(!parse(buf,p,rb,conf)||!xQueueSend(commands,&conf,0))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Check settings or wait");
    return httpd_resp_sendstr(r,"Queued");
}
