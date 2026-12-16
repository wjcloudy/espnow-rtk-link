// Inside corrections. Only the Arduino loop touches the receiver UART.
struct GpsStatus {
    uint32_t token,last;
    uint8_t profile,rx,tx,led,result;
    char reply[58];
};
struct Telemetry {Stats stats; GpsStatus gps;};
struct Extended {Telemetry legacy;indicator::Report lights;};
struct Enhanced {Extended legacy;indicator::Overlay extra;};
static_assert(sizeof(Enhanced)<=214);
GpsStatus gps{},peerGps{};
struct GpsRequest {
    uint32_t target,token,baud,command,rx,tx,led;
    bool valid() const {
        if(target>1||!token||rx>48||led>48)return false;
        // Low ten bits per level (permille), then the flash trigger.
        if(command==65531)return (baud&1023)<=1000&&((baud>>10)&1023)<=1000&&(baud>>20)<=2
            &&rx<=indicator::Traffic&&tx%16<=indicator::Traffic&&tx<96;
        if(tx>48)return false;
        if(command==65532)return baud==0||baud==38||baud==48;
        if(command==65533)return !baud&&!rx&&!tx&&!led;
        if(command==65534)return baud<=1000&&rx<=indicator::Traffic&&tx%16<=indicator::Traffic&&tx<32;
        if(command==65535)return baud<=1&&!rx&&!tx&&!led;
        if(!command)return !baud;
        return Settings::supported(baud)&&command<=std::size(gpsCommands);
    }
};
QueueHandle_t gpsJobs;
GpsRequest pendingGps{};
uint32_t gpsRetry=0,gpsDeadline=0;
bool tempUart=false;
char replyLine[96];
unsigned replyLen=0;
bool gpsQueue(const char* data){
    if(!encrypted||updating()||!data||strlen(data)>78||strspn(data,"0123456789 ")!=strlen(data))return false;
    GpsRequest job{};
    const char* next=data;
    for(auto field:{&job.target,&job.token,&job.baud,&job.command,&job.rx,&job.tx,&job.led}){
        if(*next<'0'||*next>'9')return false;
        char* end=nullptr;auto n=strtoull(next,&end,10);
        if(n>UINT32_MAX||end-next>10)return false;
        *field=uint32_t(n);
        if(field!=&job.led){if(*end!=' ')return false;next=end+1;}
        else if(*end)return false;
    }
    return job.valid()&&xQueueSend(gpsJobs,&job,0)==pdTRUE;
}
void initGps(){
    gpsJobs=xQueueCreate(2,sizeof(GpsRequest));configASSERT(gpsJobs);
    gps.token=esp_random()|1;gps.profile=pinProfile;
    gps.rx=gpsRx;gps.tx=gpsTx;gps.led=ledPin;
}
void releaseGps(){
    if(tempUart){uart_driver_delete(port);tempUart=false;gpio_reset_pin(gpio_num_t(gpsRx));gpio_reset_pin(gpio_num_t(gpsTx));}
    listenUntil=0;replyLen=0;
}
void readReply(const uint8_t* buf,int len){
    if(!listenUntil||gps.reply[0])return;
    for(int i=0;i<len;i++){
        unsigned c=buf[i];
        if(c=='$'||c=='#'){replyLen=0;}
        if(c==10||c==13){
            replyLine[replyLen]=0;
            // Never return unsolicited position sentences or arbitrary binary data.
            for(auto prefix:{"$PAIR","$PLSR","$command,","$COMMAND,","$CONFIG,COM","#MODE,","$MODE,"}){
                if(!strncmp(replyLine,prefix,strlen(prefix))){
                    snprintf(gps.reply,sizeof(gps.reply),"%.*s",int(sizeof(gps.reply)-1),replyLine);
                    announce=millis();replyLen=0;return;
                }
            }
            replyLen=0;
        }else if(c>=32&&c<127&&c!='"'&&c!='\\'&&replyLen<sizeof(replyLine)-1)replyLine[replyLen++]=c;
        else replyLen=0;
    }
}
uint8_t applyGps(const GpsRequest& q){
    if(usbBridge||updating()||switching||runUntil||!encrypted||pendingBoot()||listenUntil||directProbe)return 3;
    // Reserved control opcode uses the same per-board replay token as pin changes.
    // 65533 tests saved outputs. 65534 reuses the fixed request fields
    // for RGB permille, PWM mode, RGB mode + order bit and pixel GPIO.
    if(q.command==65533){lights::test();return 8;}
    if(q.command==65534||q.command==65531){
        auto extra=lights::overlay;
        if(q.command==65531)extra={uint16_t((q.baud>>10)&1023),uint8_t(q.baud>>20)};
        indicator::Config next{uint16_t(q.baud&1023),uint8_t(q.led),uint8_t(q.rx),uint8_t(q.tx%16),uint8_t(q.tx/16)};
        if(!lights::available(next.pin))return 4;
        return lights::install(next,true,lights::currentPins(),extra)?7:5;
    }
    if(q.command==65535)return saveLan(q.baud!=0)?6:3;
    if(!q.command||q.command==65532){
        PinMap p{uint8_t(q.rx),uint8_t(q.tx),uint8_t(q.led)};
        auto next=lights::config;
        if(q.command==65532){
            if(!boardPreset(p,q.baud))return 4;
            next={next.level,uint8_t(q.baud),indicator::Ping,q.baud?indicator::Signal:indicator::Off,0};
        }
        // Do not steal a live RMT or LEDC channel while staging a change.
        if(!p.valid()||uartReady||waitingForConfig||p.led==lights::config.pin||
           (next.pin&&(next.pin==ledPin||next.pin==p.rx||next.pin==p.tx||next.pin==p.led)))return 4;
        if(p.led!=ledPin&&!ledcAttach(p.led,PWM_HZ,PWM_BITS))return 5;
        if(!lights::install(next,true,p)){
            if(p.led!=ledPin)ledcDetach(p.led);
            return 5;
        }
        if(p.led!=ledPin){
            ledcWrite(ledPin,0);ledcDetach(ledPin);gpio_reset_pin(gpio_num_t(ledPin));
            ledPin=p.led;ledcWrite(ledPin,0);lights::refreshPwm=true;
        }
        gps.rx=gpsRx=p.rx;gps.tx=gpsTx=p.tx;gps.led=ledPin;
        return q.command==65532?9:2;
    }
    if(q.rx!=gpsRx||q.tx!=gpsTx||q.led!=ledPin)return 4;
    if(uartReady){
        if(q.baud!=(master?local.config.baud:local.config.roverBaud))return 4;
        if(uart_wait_tx_done(port,pdMS_TO_TICKS(80))!=ESP_OK)return 3;
        if(master&&uart_set_pin(port,gpsTx,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK)return 5;
    }else{
        uart_config_t c{};
        c.baud_rate=q.baud;c.data_bits=UART_DATA_8_BITS;c.parity=UART_PARITY_DISABLE;
        c.stop_bits=UART_STOP_BITS_1;c.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;c.source_clk=UART_SCLK_DEFAULT;
        if(uart_param_config(port,&c)!=ESP_OK||uart_driver_install(port,2048,0,0,nullptr,0)!=ESP_OK)return 5;
        tempUart=true;
        if(uart_set_pin(port,gpsTx,gpsRx,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK){releaseGps();return 5;}
    }
    const char* line=gpsCommands[q.command-1];
    const int n=strlen(line);
    bool sent=uart_write_bytes(port,line,n)==n&&uart_wait_tx_done(port,pdMS_TO_TICKS(160))==ESP_OK;
    if(master&&uartReady)gpio_reset_pin(gpio_num_t(gpsTx));
    if(!sent){releaseGps();return 5;}
    listenUntil=millis()+2400;replyLen=0;
    return 1;
}
void executeGps(const GpsRequest& q){
    if(!q.valid()||q.target!=unsigned(!master)||q.token!=gps.token)return;
    gps.last=q.token;
    do{gps.token=esp_random()|1;}while(gps.token==gps.last);
    gps.reply[0]=0;gps.result=applyGps(q);announce=millis();
}
void gpsTick(){
    if(listenUntil){
        if(due(listenUntil)||updating()||!encrypted)releaseGps();
        else if(tempUart||!master){
            uint8_t data[384];int n=uart_read_bytes(port,data,sizeof(data),0);
            if(n>0){readReply(data,n);if(!tempUart)for(int i=0;i<n;i++)lights::gga.feed(data[i],millis());}
        }
    }
    GpsRequest q;
    if(xQueueReceive(gpsJobs,&q,0)){
        if(q.target==unsigned(!master))executeGps(q);
        else if(!pendingGps.token&&linked()&&peerGps.token==q.token){
            pendingGps=q;gpsRetry=millis();gpsDeadline=millis()+4000;
        }
    }
    if(!pendingGps.token)return;
    if(!linked()||!rtkLive||due(gpsDeadline)||peerGps.token!=pendingGps.token){pendingGps.token=0;return;}
    if(due(gpsRetry)){
        sendFrame(frame(GPS_JOB,remoteBoot,pendingGps.token,bootId),sizeof(pendingGps),&pendingGps);
        gpsRetry=millis()+550;
    }
}
void appendGps(char* out,size_t cap){
    for(unsigned i=0;i<2;i++){
        bool localSide=i==unsigned(!master);
        const auto& g=localSide?gps:peerGps;
        size_t n=strlen(out)-1;
        snprintf(out+n,cap-n,",\"gps%u\":[%u,%u,%u,%u,%u,%u,%u,\"%s\"]}",i,
           localSide||linked()?g.token:0,g.last,g.profile,g.rx,g.tx,g.led,g.result,g.reply);
        if(localSide||(linked()&&hasLights)){
            auto l=localSide?lights::report():lights::remote;
            auto c=l.config;
            if(!c.valid()||c.pin>48)continue;
            n=strlen(out)-1;
            snprintf(out+n,cap-n,",\"light%u\":[%u,%u,%u,%u,%u,%d,%d,%d,%d,%u,%u]}",i,
                c.pwm,c.pin,c.rgb,c.level,c.order,l.fix,l.used,l.observed,l.signal,l.services,l.age);
            if(localSide||hasOverlay){
                auto extra=localSide?lights::overlay:lights::remoteOverlay;
                n=strlen(out)-2;
                snprintf(out+n,cap-n,",%u,%u]}",extra.mode,extra.level);
            }
        }
    }
}
