#include "update_key.h"
constexpr uint32_t RELEASE_ID=637;
struct Manifest {
    uint8_t magic[4]; uint32_t version,size;
    uint8_t digest[32],r[32],s[32];
};
static_assert(sizeof(Manifest)==108);
#ifndef RANGE_N16R8
#define RANGE_N16R8 0
#endif
// Application sizes from the PlatformIO partition tables, excluding the manifest.
#if RANGE_N16R8
constexpr uint32_t OTA_CAPACITY=0x640000;
#elif CONFIG_IDF_TARGET_ESP32S3
constexpr uint32_t OTA_CAPACITY=0x330000;
#else
constexpr uint32_t OTA_CAPACITY=0x140000;
#endif
bool trusted(const Manifest& m){
    if(memcmp(m.magic,RP_MAGIC,4)||m.version<RELEASE_ID||m.size<1024||m.size>OTA_CAPACITY)return false;
    // New packages authenticate with the existing pair secret. Keep the
    // P-256 verifier for the transition from a signed-only installation.
    if(!memcmp(m.s,"RP2",3)){
        uint8_t tag[32],marker[32]={'R','P','2'};
        const auto* md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
        uint8_t input[48]={'O','T','A',2};
        memcpy(input+4,&m,44);
        return !memcmp(m.s,marker,32)&&md&&
            !mbedtls_md_hmac(md,authKey,sizeof(authKey),input,sizeof(input),tag)&&
            !mbedtls_ct_memcmp(tag,m.r,sizeof(tag));
    }
    if(updateKey[0]!=4)return false;
    uint8_t hash[32];
    if(mbedtls_sha256((const unsigned char*)&m,44,hash,0))return false;
    mbedtls_ecp_group g;mbedtls_ecp_point pub;mbedtls_mpi r,s;
    mbedtls_ecp_group_init(&g);mbedtls_ecp_point_init(&pub);mbedtls_mpi_init(&r);mbedtls_mpi_init(&s);
    bool ok=!mbedtls_ecp_group_load(&g,MBEDTLS_ECP_DP_SECP256R1)&&
        !mbedtls_ecp_point_read_binary(&g,&pub,updateKey,sizeof(updateKey))&&
        !mbedtls_mpi_read_binary(&r,m.r,32)&&!mbedtls_mpi_read_binary(&s,m.s,32)&&
        !mbedtls_ecdsa_verify(&g,hash,sizeof(hash),&pub,&r,&s);
    mbedtls_mpi_free(&s);mbedtls_mpi_free(&r);mbedtls_ecp_point_free(&pub);mbedtls_ecp_group_free(&g);
    return ok;
}
bool matchesImage(const esp_partition_t *part,const Manifest& m){
    uint8_t buf[768],sha[32];
    mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);
    bool ok=part&&m.size<=part->size&&!mbedtls_sha256_starts(&ctx,0);
    for(size_t at=0;ok&&at<m.size;){
        size_t n=std::min(sizeof(buf),size_t(m.size-at));
        ok=esp_partition_read(part,at,buf,n)==ESP_OK&&!mbedtls_sha256_update(&ctx,buf,n);
        at+=n;
    }
    ok=ok&&!mbedtls_sha256_finish(&ctx,sha)&&!memcmp(sha,m.digest,32);
    mbedtls_sha256_free(&ctx);return ok;
}
struct Staging {
    const esp_partition_t* dest=nullptr;
    esp_ota_handle_t handle=0;
    Manifest spec{};
    uint32_t used=0;
    void clear(){
        if(handle)esp_ota_abort(handle);
        handle=0;used=0;dest=nullptr;
    }
    bool begin(const Manifest& m){
        if(!trusted(m))return false;
        clear();spec=m;dest=esp_ota_get_next_update_partition(nullptr);
        return dest&&dest!=esp_ota_get_running_partition()&&spec.size<=dest->size&&
            esp_ota_begin(dest,OTA_WITH_SEQUENTIAL_WRITES,&handle)==ESP_OK;
    }
    bool write(const void* bytes,unsigned len){
        if(!handle||len==0||len>spec.size-used||esp_ota_write(handle,bytes,len)!=ESP_OK)return false;
        used+=len;return true;
    }
    bool verify(){
        if(!handle||used!=spec.size)return false;
        auto old=handle;handle=0;
        return esp_ota_end(old)==ESP_OK&&matchesImage(dest,spec);
    }
} stage;
// State codes shared by /state and USB. Only the HTTP task writes during upload,
// then the Arduino task takes ownership when phase becomes RELAY or INSTALL.
enum Phase {IDLE,UPLOAD,RELAY,WAIT_REBOOT,INSTALL,RESTARTING,COMPLETE,FAILED,RECEIVING};
std::atomic<int> phase{IDLE};
std::atomic<unsigned> percent{0};
std::atomic<bool> cancelUpdate{false};
uint32_t relayStarted=0,highestAck=0;
uint32_t otaId=0,offsetOTA=0,retryOTA=0,timeoutOTA=0,resetAt=0;
std::atomic<uint32_t> verifyAt{0};
bool pendingBoot(){return verifyAt.load()!=0;}
#if RANGE_N16R8
esp_err_t cancelRelay(httpd_req_t* r){
    char value[8];
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",value,sizeof(value))!=ESP_OK||
       strcmp(value,"1")||phase.load()!=RELAY)
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Cannot stop at this stage");
    cancelUpdate=true;
    return httpd_resp_sendstr(r,"Requested");
}
esp_err_t identityDigest(httpd_req_t* r){
#ifdef RP_PROVISIONED_SLOT
    uint8_t digest[32];
    if(mbedtls_sha256((const uint8_t*)identity,sizeof(Identity),digest,0))return ESP_FAIL;
    httpd_resp_set_type(r,"application/octet-stream");
    return httpd_resp_send(r,(const char*)digest,sizeof(digest));
#else
    return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Use the private package for this build");
#endif
}
#endif
bool pairedUpload=false;
unsigned otaTarget=0;
bool handshake=false,radioCopy=false;
int previousPercent=-1;
bool claimUpdate(int next){
#if RANGE_N16R8
    if(fleet::checkingRate)return false;
#endif
    int old=phase.load();
    return (old==IDLE||old==FAILED||old==COMPLETE)&&phase.compare_exchange_strong(old,next);
}
bool updating(){int p=phase.load();return (p>=UPLOAD&&p<=RESTARTING)||p==RECEIVING;}
void updateError(){
    if(radioCopy){radioCopy=false;logLineUSB("PROBE failed=radio_copy_unconfirmed done=failed");}
    stage.clear();resetAt=0;phase=FAILED;
    message("Update stopped. Previous firmware retained.");logLineUSB("UPDATE stopped");
}
// A radio-installed image must hear its authenticated peer before commit.
// Local-only updates made without a link keep their independent recovery path.
bool requirePeer=false,peerVerified=false;
uint32_t proofDeadline=0;
bool selectImage(bool paired){
    if(prefs.putUInt("verifySlot",paired?stage.dest->address:0)!=4)return false;
    return esp_ota_set_boot_partition(stage.dest)==ESP_OK;
}
void initBootCheck(){
    esp_ota_img_states_t state;
    if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK&&state==ESP_OTA_IMG_PENDING_VERIFY){
        requirePeer=prefs.getUInt("verifySlot",0)==esp_ota_get_running_partition()->address;
        proofDeadline=millis()+40000;
        verifyAt=millis()+6500;
    }
}
void bootCheck(){
    if(verifyAt&&due(verifyAt)){
        if(requirePeer&&!peerVerified&&!due(proofDeadline))return;
        esp_now_peer_info_t info{};
        if((requirePeer&&!peerVerified)||!esp_now_is_peer_exist(peer)||esp_now_get_peer(peer,&info)!=ESP_OK||info.encrypt!=encrypted||
           (RANGE_USB_NCM&&!setupAP&&prefs.getBool("wired",false)&&!usbLan)||
           (!master&&(savedAP||usbLan)&&(!(hotspot||usbLan)||!server))||ESP.getFreeHeap()<26000||
           esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK)esp_ota_mark_app_invalid_rollback_and_reboot();
        if(prefs.isKey("verifySlot"))prefs.remove("verifySlot");
        verifyAt=0;
    }
    if(resetAt&&due(resetAt))ESP.restart();
}
bool receiveHttp(httpd_req_t *r,void* ptr,size_t n){
    size_t done=0;
    while(done<n){
        int len=httpd_req_recv(r,(char*)ptr+done,n-done);
        if(len<=0)return false;
        done+=len;
    }return true;
}
esp_err_t otaPost(httpd_req_t *r){
    char value[12]={};
    if(httpd_req_get_hdr_value_str(r,"X-RangePair",value,sizeof(value))!=ESP_OK||strcmp(value,"1")||
       httpd_req_get_hdr_value_str(r,"X-Target",value,sizeof(value))!=ESP_OK||strlen(value)!=1||
       value[0]<'1'||value[0]>'3')return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Bad target");
    unsigned target=value[0]-'0';
#if RANGE_N16R8
    if((fleet::wifi&&!fleet::savedWifi())||(roverNet!=4&&target!=2))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Wait for a saved link mode and update extra rovers individually");
#endif
    // Public target numbers are absolute. The transfer engine uses bit 0
    // for the peer and bit 1 for the local board, regardless of uploader.
    if(master)target=((target&1)<<1)|((target&2)>>1);
#if RANGE_N16R8
    if(master&&(target&1)&&roverStatus.walking)
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Finish rover walk first");
#endif
    if(lanRestart||updating()||tunnelActive||verifyAt||switching||waiting||trial||stationBusy()||runUntil||apAt||(book&&book->running)||
       ((target&1)&&(!encrypted||!lastOk||millis()-lastOk>5000)))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Stop tests and tunnel. Peer needs encrypted link.");
    // A direct relay temporarily suspends heartbeats while transferring.
    // Capture the requirement before reading a potentially long upload.
    const bool fromRelay=httpd_req_get_hdr_value_str(r,"X-Pair-Relay",value,sizeof(value))==ESP_OK&&!strcmp(value,"1");
    const bool expectPeer=(target&1)||fromRelay||(encrypted&&lastOk&&millis()-lastOk<5000);
    Manifest m{};
    if(r->content_len<sizeof(m)||!receiveHttp(r,&m,sizeof(m))||m.size!=r->content_len-sizeof(m)||!trusted(m))
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Package authentication failed");
    if(!claimUpdate(UPLOAD))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Update in progress");
    percent=0;cancelUpdate=false;
    if(!stage.begin(m)){updateError();return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"OTA partition unavailable");}
    uint8_t buf[1024];
    while(stage.used<m.size){
        unsigned n=std::min(unsigned(sizeof(buf)),unsigned(m.size-stage.used));
        if(!receiveHttp(r,buf,n)||!stage.write(buf,n)){
            updateError();return httpd_resp_send_err(r,HTTPD_500_INTERNAL_SERVER_ERROR,"Upload interrupted");
        }
        percent=stage.used*100/m.size;
    }
    if(!stage.verify()){updateError();return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Image verification failed");}
    pairedUpload=expectPeer;otaTarget=target;otaId=esp_random()|1;offsetOTA=0;handshake=false;
    highestAck=0;relayStarted=millis();timeoutOTA=millis()+45000;retryOTA=millis()+350;percent=0;
    phase=(target&1)?RELAY:INSTALL;
    return httpd_resp_sendstr(r,"Verified");
}
// USB command from either board. Only transmit the verified running partition.
// The peer checks the signature and SHA-256 before selecting its new boot slot.
bool startRadioCopy(const char *hex){
    Manifest m{};
    if(lanRestart||!encrypted||tunnelActive||trial||alternate||verifyAt||resetAt||switching||runUntil||
       (!master&&(waiting||apAt||book->running))||strlen(hex)!=sizeof(m)*2||
       strspn(hex,"0123456789abcdef")!=sizeof(m)*2)return false;
    for(size_t i=0;i<sizeof(m);i++){
        char b[]={hex[2*i],hex[2*i+1],0};
        ((uint8_t*)&m)[i]=strtoul(b,nullptr,16);
    }
    const auto* current=esp_ota_get_running_partition();
    if(m.version!=RELEASE_ID||!trusted(m)||!matchesImage(current,m)||!claimUpdate(RELAY))return false;
    stage.dest=current;stage.spec=m;radioCopy=true;otaTarget=1;
    otaId=esp_random()|1;offsetOTA=0;handshake=false;previousPercent=-1;
    highestAck=0;cancelUpdate=false;percent=0;retryOTA=millis();timeoutOTA=millis()+15000;
    logLineUSB("PROBE start=radio_copy");return true;
}
// Only accept the signed firmware format. A lost ACK is answered with the
// already-written offset. No duplicate writes on a retry.
void incomingOTA(const Event& e){
    const Header& h=e.h;
    if(lanRestart||!encrypted||tunnelActive||trial||alternate||(verifyAt&&h.kind!=FW_STATUS)||!h.id||resetAt)return;
    auto answer=[&](uint32_t n){sendFrame(frame(FW_REPLY,h.id,h.seq,n));};
    if(h.kind==FW_STATUS&&e.length==sizeof(Manifest)){
        Manifest m;memcpy(&m,e.tag,sizeof(m));
        if(phase!=RECEIVING&&m.version==RELEASE_ID&&trusted(m)&&matchesImage(esp_ota_get_running_partition(),m)){
            peerVerified=true;
            bootCheck();
            if(!verifyAt)answer(m.size);
        }
        else answer(0);
        return;
    }
    if(h.kind==FW_BEGIN&&e.length==sizeof(Manifest)){
        Manifest m;memcpy(&m,e.tag,sizeof(m));
        if(phase!=RECEIVING){
            if(switching||runUntil||(book&&book->running)||(!master&&(waiting||apAt))||!trusted(m)||!claimUpdate(RECEIVING))return;
            if(!stage.begin(m)){updateError();answer(UINT32_MAX);return;}
        }else if(h.id!=otaId||memcmp(&stage.spec,&m,sizeof(m))){
            return;
        }
        phase=RECEIVING;otaId=h.id;timeoutOTA=millis()+45000;answer(stage.used);return;
    }
    if(phase!=RECEIVING||h.id!=otaId)return;
    if(h.kind==FW_ABORT){updateError();return;}
    if(h.kind==FW_WRITE){
        if(h.seq==stage.used&&!stage.write(e.tag,e.length)){updateError();answer(UINT32_MAX);return;}
        timeoutOTA=millis()+45000;percent=stage.used*100/stage.spec.size;
        answer(stage.used);return;
    }
    if(h.kind==FW_COMMIT){
        if(!stage.verify()||!selectImage(true)){
            updateError();answer(UINT32_MAX);return;
        }
        phase=RESTARTING;answer(stage.used);resetAt=millis()+600;
    }
}
void otaTick(){
    int p=phase.load();
    if(p==RECEIVING){if(due(timeoutOTA))updateError();return;}
    if(p!=RELAY&&p!=WAIT_REBOOT&&p!=INSTALL)return;
    if((p==RELAY&&(cancelUpdate||(!radioCopy&&millis()-relayStarted>900000)))||due(timeoutOTA)){
        if(p==RELAY)sendFrame(frame(FW_ABORT,otaId));
        updateError();return;
    }
    if(!due(retryOTA))return;
    if(p==INSTALL){
        if(!selectImage(pairedUpload)){updateError();return;}
        percent=100;phase=RESTARTING;resetAt=millis()+1700;return;
    }
    Kind op=p==WAIT_REBOOT?FW_STATUS:!handshake?FW_BEGIN:offsetOTA==stage.spec.size?FW_COMMIT:FW_WRITE;
    uint8_t buf[208];const void *data=nullptr;unsigned len=0;
    if(op==FW_BEGIN||op==FW_STATUS){data=&stage.spec;len=sizeof(Manifest);}
    if(op==FW_WRITE){
        len=std::min(208u,unsigned(stage.spec.size-offsetOTA));data=buf;
        if(esp_partition_read(stage.dest,offsetOTA,buf,len)!=ESP_OK){updateError();return;}
    }
    // Distinct reply IDs keep delayed begin/commit ACKs out of data and reboot checks.
    const uint32_t token=op==FW_STATUS?UINT32_MAX:op==FW_BEGIN?UINT32_MAX-1:offsetOTA;
    Header h=frame(op,otaId,token);
    sendFrame(h,len,data);
    uint32_t end=millis()+(op==FW_WRITE?145:1200);
    Event ack{};
    while(!due(end)){
        tickLed();
        if(!nextEvent(ack,pdMS_TO_TICKS(3)))continue;
        auto &a=ack.h;
        if(a.kind!=FW_REPLY||a.id!=otaId||a.seq!=token)continue;
        if(a.count>stage.spec.size){updateError();return;}
        if(op==FW_STATUS){
            if(a.count!=stage.spec.size){updateError();return;}
            if(radioCopy){
                radioCopy=false;
                logfUSB("PROBE installed=%u done=ok\n",unsigned(stage.spec.version));
            }
            percent=100;phase=(otaTarget&2)?INSTALL:COMPLETE;retryOTA=millis()+700;return;
        }
        if(a.count>highestAck){highestAck=a.count;timeoutOTA=millis()+(radioCopy?30000:45000);}
        handshake=true;offsetOTA=a.count;percent=offsetOTA*100/stage.spec.size;
        if(radioCopy&&int(percent.load())!=previousPercent){
            previousPercent=percent.load();logfUSB("PROBE progress=%d\n",previousPercent);
        }
        if(op==FW_COMMIT){phase=WAIT_REBOOT;timeoutOTA=millis()+75000;retryOTA=millis()+8500;}

        return;
    }
    retryOTA=millis()+((op==FW_STATUS)?1600:80);
    if(op==FW_COMMIT){
        // A missing final ACK may mean the master already restarted. Ask it
        // to verify its running image before changing the local boot slot.
        phase=WAIT_REBOOT;timeoutOTA=millis()+75000;retryOTA=millis()+8500;
    }else if(op==FW_WRITE)handshake=false;
}
