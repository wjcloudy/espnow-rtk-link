// A separate task owns the diagnostic sockets. The main loop keeps pumping
// ESP-NOW, including its lease and the fragments needed for TCP acknowledgments.
std::atomic<bool> probing{false},directProbe{false};
Manifest relaySpec{};
enum Probe { WEB, DIRECT, ECHO_TCP, ECHO_UDP, COPY_ROVER, SCAN_ROVER, RTK_SOCKET, RTK_WEB, CLIENT, AUTH_TEST };
static const uint32_t remoteAddr=inet_addr("192.168.4.1");
struct ProbeSocket{
    int fd=-1;
    management::Client* tls=nullptr;
    ~ProbeSocket(){if(tls&&mbedtls_ssl_get_peer_cert(&tls->ssl))mbedtls_ssl_close_notify(&tls->ssl);delete tls;if(fd>=0)close(fd);}
    bool secure(){
        if(!connectTo(443))return false;
        tls=new(std::nothrow) management::Client;
        return tls&&tls->connect(&fd);
    }
    int readSome(char* data,unsigned len){
        return mbedtls_ssl_read(&tls->ssl,(uint8_t*)data,len);
    }
    bool connectTo(int port,bool udp=false){
        fd=socket(AF_INET,udp?SOCK_DGRAM:SOCK_STREAM,0);
        if(fd<0)return false;
        sockaddr_in addr{};addr.sin_family=AF_INET;
        if(!directProbe){
            addr.sin_addr.s_addr=inet_addr("192.168.5.1");
            if(bind(fd,(sockaddr*)&addr,sizeof(addr))<0)return false;
        }
        addr.sin_addr.s_addr=remoteAddr;addr.sin_port=htons(port);
        timeval tv{5,0};
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
        int flags=fcntl(fd,F_GETFL,0);fcntl(fd,F_SETFL,flags|O_NONBLOCK);
        int rc=connect(fd,(sockaddr*)&addr,sizeof(addr));
        if(rc<0&&errno!=EINPROGRESS)return false;
        if(rc<0){
            fd_set wr;FD_ZERO(&wr);FD_SET(fd,&wr);
            if(select(fd+1,nullptr,&wr,nullptr,&tv)<=0){errno=ETIMEDOUT;return false;}
            int err=0;socklen_t len=sizeof(err);
            if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&err,&len)<0)return false;
            if(err){errno=err;return false;}
        }
        fcntl(fd,F_SETFL,flags);
        return true;
    }
    bool writeAll(const void* ptr,size_t size){
        auto p=(const uint8_t*)ptr;
        while(size){
            int n=tls?mbedtls_ssl_write(&tls->ssl,p,std::min(size,size_t(2048))):send(fd,p,size,0);if(n<=0)return false;
            size-=n;p+=n;
        }
        return true;
    }
    bool http(String& body,bool post=false,bool rtk=false,bool scan=false){
        if(!secure())return false;
        char request[420];
        const char *method=(scan||post)?"POST":"GET";
        const char *path=scan?"/rtk":post?"/update":rtk?"/rtk/state":"/state";
        int used=snprintf(request,sizeof(request),"%s %s HTTP/1.1\r\nHost: 192.168.4.1\r\nAuthorization: %s\r\nX-RangePair-Device: %s\r\nX-RangePair: 1\r\nConnection: close\r\n%sContent-Length: %u\r\n\r\n",
            method,path,dashAuth,management::device,post?"X-Target: 2\r\nX-Pair-Relay: 1\r\nContent-Type: application/octet-stream\r\n":"",
            post?unsigned(sizeof(relaySpec)+relaySpec.size):scan?9u:0u);
        if(used<=0||used>=sizeof(request)||!writeAll(request,used))return false;
        if(scan&&!writeAll("wifi scan",9))return false;
        if(post){
            if(!writeAll(&relaySpec,sizeof(relaySpec)))return false;
            uint8_t buf[1460];
            uint32_t last=0;
            for(uint32_t i=0;i<relaySpec.size;){
                size_t n=std::min(size_t(relaySpec.size-i),sizeof(buf));
                if(esp_partition_read(esp_ota_get_running_partition(),i,buf,n)!=ESP_OK||!writeAll(buf,n))return false;
                i+=n;
                if(i-last>=32768||i==relaySpec.size){last=i;logfUSB("PROBE progress=%u\n",unsigned(i*100/relaySpec.size));}
            }
        }
        char b[640];uint32_t until=millis()+11000;int start=-1,length=0;
        while(body.length()<6600&&!due(until)){
            int n=readSome(b,sizeof(b));if(n<=0)break;
            body.concat(b,n);
            if(start<0&&(start=body.indexOf("\r\n\r\n"))>=0){
                int cl=body.indexOf("Content-Length:");
                if(cl<0)return false;
                length=atoi(body.c_str()+cl+15);start+=4;
                if(length<1||length>5600)return false;
            }
            if(start>0&&body.length()>=size_t(start+length)){
                if(!body.startsWith("HTTP/1.1 200")){logLineUSB("PROBE failed=HTTP_rejected");return false;}
                body.remove(0,start);return true;
            }
        }
        return false;
    }
};
uint32_t numberIn(const String& json,const char *key,uint32_t fallback=0){
    int at=json.indexOf(key);return at<0?fallback:strtoul(json.c_str()+at+strlen(key),nullptr,10);
}
bool remotePending=true;
uint32_t remotePatch=0;
bool probeWeb(uint32_t& boot,uint32_t& rev,bool forCopy){
    ProbeSocket sock;String body;
    uint32_t t=millis();
    if(!sock.http(body)||!body.startsWith("{\"fw\":6,")||body.indexOf("\"history\":[")<0){
        logfUSB("PROBE failed=rover_HTTP errno=%d bytes=%u\n",errno,body.length());return false;
    }
    remotePending=numberIn(body,"\"bootPending\":",1)!=0;
    remotePatch=numberIn(body,"\"netver\":",1);
    boot=numberIn(body,"\"boot\":");rev=numberIn(body,"\"rev\":",600);
    logfUSB("PROBE http=200 ms=%lu rev=%lu netver=%d boot=%lu tunnel=%lu clients=%lu rx=%lu tx=%lu drop=%lu heap=%lu walk=%lu samples=%lu\n",
      millis()-t,rev,int(remotePatch),boot,numberIn(body,"\"tunnel\":"),numberIn(body,"\"clients\":"),numberIn(body,"\"iprx\":"),numberIn(body,"\"iptx\":"),numberIn(body,"\"ipdrop\":"),numberIn(body,"\"heap\":"),numberIn(body,"\"logging\":"),numberIn(body,"\"count\":"));
    if(forCopy&&(numberIn(body,"\"tunnel\":")||numberIn(body,"\"ota\":")==1||numberIn(body,"\"logging\":")||numberIn(body,"\"busy\":")||numberIn(body,"\"pending\":")||!numberIn(body,"\"enc\":"))){
        logLineUSB("PROBE failed=stop_tunnel_walk_or_tests_and_check_encryption");return false;
    }
    return true;
}
bool joinRover(){
    // AP MAC allocation varies by chip. Verify the rover using its TLS pin.
    WiFi.setAutoReconnect(false);
    WiFi.begin(SSID,accessConfig.wifi,CHANNEL);
    uint32_t end=millis()+11500;
    while(!due(end)){
        if(WiFi.status()==WL_CONNECTED&&WiFi.localIP()[0]!=0&&WiFi.BSSID()&&
           WiFi.SSID()==SSID&&WiFi.channel()==CHANNEL&&WiFi.gatewayIP()==IPAddress(192,168,4,1)){
            logfUSB("PROBE wifi=joined rssi=%d\n",WiFi.RSSI());return true;
        }
        delay(70);
    }
    logfUSB("PROBE failed=hotspot_unreachable status=%d\n",int(WiFi.status()));return false;
}
// The USB master temporarily becomes a real Wi-Fi client of the rover.
 // Send a random datagram via ESP-NOW to that client. Wi-Fi must return the
 // exact payload to the bound STA socket. No third Wi-Fi adapter is needed.
bool downstreamCheck(){
    if(!joinRover()||!tunnelActive)return false;
    {ProbeSocket server;if(!server.secure())return false;}
    ProbeSocket client;
    client.fd=socket(AF_INET,SOCK_DGRAM,0);if(client.fd<0)return false;
    sockaddr_in self{};self.sin_family=AF_INET;self.sin_addr.s_addr=uint32_t(WiFi.localIP());
    socklen_t len=sizeof(self);
    if(bind(client.fd,(sockaddr*)&self,len)<0||getsockname(client.fd,(sockaddr*)&self,&len)<0)return false;
    timeval timeout{1,0};setsockopt(client.fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    unsigned ok=0;
    for(int i=0;i<5&&tunnelActive;i++){
        uint8_t token[480],result[480];esp_fill_random(token,sizeof(token));
        uint32_t before=ipTx.load();
        if(!sendEchoDatagram(5091,self.sin_addr.s_addr,ntohs(self.sin_port),token,sizeof(token)))break;
        sockaddr_in from{};len=sizeof(from);
        int n=recvfrom(client.fd,result,sizeof(result),0,(sockaddr*)&from,&len);
        if(n==sizeof(token)&&from.sin_addr.s_addr==inet_addr("192.168.5.1")&&ntohs(from.sin_port)==5091&&
           ipTx.load()>before&&!memcmp(token,result,sizeof(token)))ok++;
        delay(50);
    }
    logfUSB("PROBE client=%u/5 path=ESP-NOW_to_rover_to_Wi-Fi\n",ok);
    return ok>0;
}
// Bench check against this pair only. No credentials are sent on failures.
bool authTest(){
    for(bool post:{false,true}){
        ProbeSocket plain;
        const char *req=post?"POST /cmd HTTP/1.1\r\nHost: invalid\r\nContent-Length: 0\r\n\r\n":
            "GET / HTTP/1.1\r\nHost: invalid\r\n\r\n";
        if(!plain.connectTo(80)||!plain.writeAll(req,strlen(req)))return false;
        char response[224]={};int used=0;
        while(!strstr(response,"\r\n\r\n")){
            int n=recv(plain.fd,response+used,sizeof(response)-1-used,0);
            if(n<=0)return false;
            used+=n;
        }
        if(strstr(response,"WWW-Authenticate")||strstr(response,"invalid")||
           strncmp(response,post?"HTTP/1.1 405":"HTTP/1.1 302",12)||
           (!post&&!strstr(response,"\r\nLocation: https://192.168.4.1/\r\n")))return false;
    }
    // Exercise browser authentication separately from the paired device token.
    if(!accessConfig.generation&&strcmp(PASS,setupWifi)){
        ProbeSocket web;
        char request[192],line[96]{};
        int n=snprintf(request,sizeof(request),"GET /access HTTP/1.1\r\nHost: 192.168.4.1\r\nAuthorization: %s\r\nConnection: close\r\n\r\n",dashAuth);
        if(!web.secure()||!web.writeAll(request,n)||web.readSome(line,sizeof(line)-1)<12||
           strncmp(line,"HTTP/1.1 200",12))return false;
        logLineUSB("PROBE browser_login=200");
    }
    for(bool invalid:{false,true}){
        ProbeSocket check;
        if(!check.secure())return false;
        const char *request=invalid?
            "POST /update HTTP/1.1\r\nHost: 192.168.4.1\r\nAuthorization: Basic invalid\r\nConnection: close\r\nContent-Length: 0\r\n\r\n":
            "GET /state HTTP/1.1\r\nHost: 192.168.4.1\r\nConnection: close\r\n\r\n";
        if(!check.writeAll(request,strlen(request)))return false;
        char line[128]{};
        int n=check.readSome(line,sizeof(line)-1);
        if(n<12||strncmp(line,"HTTP/1.1 401",12))return false;
    }
    {
        ProbeSocket socket;
        uint8_t wrong[32]{};
        if(!socket.connectTo(443))return false;
        socket.tls=new(std::nothrow) management::Client;
        if(!socket.tls||socket.tls->connect(&socket.fd,wrong)||
           !mbedtls_ssl_get_peer_cert(&socket.tls->ssl))return false;
    }
    logLineUSB("PROBE auth=redirect302 post=405 missing=401 wrong=401 wrong_pin=rejected");
    uint32_t boot,rev;
    return probeWeb(boot,rev,false);
}
bool runProbe(Probe op){
    if(op==RTK_WEB){
        ProbeSocket sock;String body;
        if(!sock.http(body,false,true)||body.indexOf("\"uartFrames\":")<0)return false;
        logfUSB("PROBE rtk=%s\n",body.c_str());return true;
    }
    if(op==CLIENT)return downstreamCheck();
    if(directProbe&&!joinRover())return false;
    if(op==AUTH_TEST)return authTest();
    if(op==SCAN_ROVER){
        ProbeSocket web;String body;
        return web.http(body,false,false,true)&&body=="Queued";
    }
    if(op==RTK_SOCKET){
        ProbeSocket stream,web;String body;
        if(!stream.connectTo(2101))return false;
        delay(700);
        if(!web.http(body,false,true)||body.indexOf("\"tcp\":1")<0)return false;
        logLineUSB("PROBE rtcm_tcp=connected");return true;
    }
    if(op==WEB||op==DIRECT||op==COPY_ROVER){
        uint32_t boot,rev;
        if(!probeWeb(boot,rev,op==COPY_ROVER))return false;
        if(op!=COPY_ROVER)return true;
        if(!trusted(relaySpec)||relaySpec.version!=RELEASE_ID||!matchesImage(esp_ota_get_running_partition(),relaySpec)){
            logLineUSB("PROBE failed=master_image_does_not_match_signed_release");return false;
        }
        {
            ProbeSocket sock;String body;
            if(!sock.http(body,true)||body!="Verified"){logLineUSB("PROBE failed=upload_unconfirmed");return false;}
        }
        logLineUSB("PROBE uploaded=verified waiting=reboot");
        WiFi.disconnect(false,false);delay(250);
        // Resume encrypted pings and peer telemetry during the boot check.
        // Keep the command lock until the new slot is confirmed over HTTPS.
        esp_wifi_set_protocol(WIFI_IF_STA,BGN|WIFI_PROTOCOL_LR);
        esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE);
        directProbe=false;delay(12500);directProbe=true;delay(300);
        if(!joinRover())return false;
        uint32_t b,v;
        if(!probeWeb(b,v,false)||b==boot||v!=RELEASE_ID||remotePending||remotePatch!=3){logLineUSB("PROBE failed=reboot_not_verified");return false;}
        logfUSB("PROBE installed=%u\n",unsigned(v));return true;
    }
    bool udp=op==ECHO_UDP;ProbeSocket sock;
    if(!sock.connectTo(5090,udp)){logfUSB("PROBE failed=echo_connect errno=%d\n",errno);return false;}
    sockaddr_in origin{};socklen_t addrLen=sizeof(origin);
    if(udp){
        if(getsockname(sock.fd,(sockaddr*)&origin,&addrLen)!=0||!origin.sin_port){logLineUSB("PROBE failed=UDP_bind");return false;}
        timeval tv{1,250000};setsockopt(sock.fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
    }
    uint8_t out[480],in[480];esp_fill_random(out,sizeof(out));
    uint32_t t=millis(),bytes=0,attempted=0;
    do{
        attempted++;memcpy(out,&attempted,4);
        if(udp?!sendEchoDatagram(ntohs(origin.sin_port),remoteAddr,5090,out,sizeof(out)):!sock.writeAll(out,sizeof(out))){
            logfUSB("PROBE failed=send errno=%d\n",errno);return false;
        }
        unsigned got=0;
        do{
            int n=recv(sock.fd,in+got,sizeof(in)-got,0);if(n<=0)break;
            got+=n;
        }while(!udp&&got<sizeof(in));
        if(got!=sizeof(out)||memcmp(in,out,sizeof(out))){
            if(!udp){logLineUSB("PROBE failed=invalid_TCP_reply");return false;}
            continue;
        }
        bytes+=got;
    }while(millis()-t<5000);
    unsigned elapsed=std::max(1u,unsigned(millis()-t));
    logfUSB("PROBE echo=%s bytes=%lu attempts=%lu ms=%u kbps=%.2f\n",udp?"UDP":"TCP",bytes,attempted,elapsed,bytes*8.0/elapsed);
    return bytes>0;
}
void probeWorker(void* ptr){
    bool ok=runProbe(Probe(uintptr_t(ptr)));
    if(directProbe||Probe(uintptr_t(ptr))==CLIENT){WiFi.disconnect(false,false);delay(250);directProbe=true;}
    logfUSB("PROBE done=%s tx=%u rx=%u drop=%u\n",ok?"ok":"failed",ipTx.load(),ipRx.load(),ipDrops.load());
    probing=false;vTaskDelete(nullptr);
}
void probeCommand(const char* arg,const char* token){
    if(setupAP||stationBusy()||!master||!encrypted||trial||alternate||updating()||verifyAt||probing||directProbe||!arg){
        logLineUSB("PROBE failed=busy_or_encryption_off done=failed");return;
    }
    int op=!strcmp(arg,"auth")?AUTH_TEST:!strcmp(arg,"scan")?SCAN_ROVER:!strcmp(arg,"rtktcp")?RTK_SOCKET:!strcmp(arg,"rtk")?RTK_WEB:!strcmp(arg,"web")?WEB:!strcmp(arg,"wifi")?DIRECT:!strcmp(arg,"tcp")?ECHO_TCP:
           !strcmp(arg,"udp")?ECHO_UDP:!strcmp(arg,"install")?COPY_ROVER:!strcmp(arg,"client")?CLIENT:-1;
    bool direct=op==AUTH_TEST||op==SCAN_ROVER||op==RTK_SOCKET||op==DIRECT||op==COPY_ROVER;
#if RANGE_N16R8
    if(fleet::checkingRate||(fleet::wifi&&(direct||op==CLIENT))){
        logLineUSB("PROBE failed=direct_wifi_in_use done=failed");return;
    }
#endif
    if(op<0||(op==CLIENT&&uplink)||(direct&&(tunnelActive||uplink||requestTunnel))||(!direct&&!tunnelActive)){
        logLineUSB("PROBE failed=check_tunnel_or_uplink done=failed");return;
    }
    if(op==COPY_ROVER){
        if(!token||strlen(token)!=sizeof(relaySpec)*2||strspn(token,"0123456789abcdef")!=sizeof(relaySpec)*2){
            logLineUSB("PROBE failed=manifest_required done=failed");return;
        }
        for(size_t i=0;i<sizeof(relaySpec);i++){
            char pair[]={token[i*2],token[i*2+1],0};
            ((uint8_t*)&relaySpec)[i]=strtoul(pair,nullptr,16);
        }
    }
    probing=true;directProbe=direct;
    logfUSB("PROBE start=%s\n",arg);
    if(xTaskCreate(probeWorker,"rpcheck",16384,(void*)uintptr_t(op),2,nullptr)!=pdPASS){
        probing=directProbe=false;logLineUSB("PROBE failed=memory done=failed");
    }
}
