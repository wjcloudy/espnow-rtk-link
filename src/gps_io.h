// Rover-only I/O. Mode 2 is deliberately temporary. A reboot restores the console.
// One read-only raw RTCM subscriber is allowed on the local network.
uint32_t ioMode=1,netFrames=0,netDrops=0,uartFrames=0,hostBytes=0,gpsBytes=0,lastHost=0;
WiFiServer streamServer(2101,1);
WiFiClient subscriber;
bool listening=false;
QueueHandle_t outputCommands;
// Only the base queues outbound radio frames. The rover assembles in
// fifo[0] and uses the following slots to queue complete UART messages.
uint32_t uartDrops=0;
uint32_t listenUntil=0;
unsigned backlog=0,head=0;
void setOutput(unsigned output){
    if(output>2||master)return;
    if(output==2&&(!uartReady||(!hotspot&&!usbLan)||!encrypted||!ready()))return;
    if(output!=2&&prefs.getUChar("rtkOut",1)!=output&&prefs.putUChar("rtkOut",output)!=1){
        local.errors++;return;
    }
    if(output==ioMode)return;
    if(output==2){
        dataPort().flush();
        while(dataPort().available())dataPort().read();
        uart_flush_input(port);
    }
    ioMode=output;usbBridge=output==2;
    uartDrops+=backlog;local.drops+=backlog;backlog=0;
}
void publish(const Frame& f){
    if(subscriber){
        // Disconnect a slow client instead of blocking or splicing frames.
        int written=send(subscriber.fd(),f.data,f.len,MSG_DONTWAIT);
        if(written!=f.len){subscriber.stop();netDrops++;}
        else netFrames++;
    }
    if(!ioMode)return;
    if(backlog==buffers::gpsSlots()){head=(head+1)%buffers::gpsSlots();uartDrops++;local.drops++;backlog--;}
    fifo[1+(head+backlog++)%buffers::gpsSlots()]=f;
}
void serviceGps(){
    unsigned output;
    if(xQueueReceive(outputCommands,&output,0))setOutput(output);
    if(!rtkLive||!uartReady||!ready()){
        uartDrops+=backlog;local.drops+=backlog;backlog=0;
    }
    if(usbBridge&&(!uartReady||(!hotspot&&!usbLan)||!encrypted||updating())){
        // Temporary injection must never enable a previously disabled GPS TX.
        setOutput(prefs.getUChar("rtkOut",1)==0?0:1);
    }
    bool serve=(hotspot||usbLan)&&uartReady&&rtkLive;
    if(!serve&&listening){subscriber.stop();streamServer.end();listening=false;}
    if(serve&&!listening){streamServer.begin();listening=true;}
    if(listening){
        if(!subscriber||!subscriber.connected()){
            subscriber=streamServer.accept();
            if(subscriber){
                auto a=subscriber.remoteIP();
                if(a[0]!=192||a[1]!=168||a[2]!=roverNet)subscriber.stop();
                else subscriber.setNoDelay(true);
            }
        }
        if(subscriber&&subscriber.available())subscriber.stop();
    }
    if(!uartReady)return;
    if(!usbBridge&&!listenUntil){
        uint8_t rx[1024];
        int n=uart_read_bytes(port,rx,sizeof(rx),0);
        auto now=millis();
        for(int i=0;i<n;i++)lights::gga.feed(rx[i],now);
    }
    if(!usbBridge&&!backlog)return;
    size_t space=0;
    if(uart_get_tx_buffer_free_size(port,&space)!=ESP_OK)return;

    if(usbBridge){
        uint8_t data[512];
        int n=std::min(int(sizeof(data)),dataPort().availableForWrite());
        if(n>0){
            int got=uart_read_bytes(port,data,n,0);
            if(got>0){
                auto now=millis();
                for(int i=0;i<got;i++)lights::gga.feed(data[i],now);
                gpsBytes+=dataPort().write(data,got);
            }
        }
        unsigned take=std::min(unsigned(sizeof(data)),std::min(unsigned(space),unsigned(dataPort().available())));
        if(take){
            size_t got=dataPort().readBytes(data,take);
            if(got&&uart_write_bytes(port,data,got)==int(got))hostBytes+=got;
            lastHost=millis();
        }
    }
    if(!backlog)return;
    auto& f=fifo[1+head];
    if(millis()-f.born>maxAge){uartDrops++;local.drops++;}
    else{
        // Host commands take precedence until a quiet gap. Queue each RTCM
        // message in one write, and discard stale data during long uploads.
        if((usbBridge&&(dataPort().available()||millis()-lastHost<8))||
           space<f.len||4096-space>local.config.roverBaud/40)return;
        if(uart_write_bytes(port,f.data,f.len)==int(f.len))uartFrames++;
        else {uartDrops++;local.drops++;}
    }
    head=(head+1)%buffers::gpsSlots();backlog--;
}
