// This key is ephemeral. Only encrypted per-rover ESP-NOW messages carry it.
// No control message, address or IP fragment is accepted on the group path.
bool oneCopy=false,groupReady=false;
uint32_t groupId=0,groupBase=0,ackBoot[extra+1]{},offerAt[extra+1]{},broadcasts=0;
uint8_t groupKey[32]{};
void rotateGroup(){
    esp_fill_random(groupKey,sizeof(groupKey));
    groupId=esp_random()|1;
    memset(ackBoot,0,sizeof(ackBoot));
    memset(offerAt,0,sizeof(offerAt));
}
uint32_t receiverId(int slot){return slot?list[slot-1].boot:corrections::remoteBoot;}
bool synchronized(int slot){return slot?list[slot-1].ready():corrections::ready();}
bool groupActive(){
    if(!oneCopy||!groupReady||!encrypted||wifi||!mask||!groupId||!corrections::ready())return false;
    unsigned peers=0;
    for(int slot=0;slot<=extra;slot++){
        if(slot&&!used(slot-1))continue;
        if(!synchronized(slot))continue;
        if(!receiverId(slot)||ackBoot[slot]!=receiverId(slot))return false;
        peers++;
    }
    return peers>1;
}
void offerGroup(){
    if(!master||!encrypted||!oneCopy||wifi||!groupReady||!mask||updating()||switching||trial||runUntil||broadScan())return;
    for(int slot=0;slot<=extra;slot++){
        if(slot&&!used(slot-1))continue;
        uint32_t id=receiverId(slot);
        if(!id||!synchronized(slot)||ackBoot[slot]==id||!due(offerAt[slot]))continue;
        offerAt[slot]=millis()+1200;
        sendFrame(frame(GROUP_KEY,bootId,groupId,id),sizeof(groupKey),groupKey,slot);
        break;
    }
}
void groupControl(const Event& e){
    const auto& h=e.h;
    if(!encrypted||wifi||updating()||switching||!h.seq)return;
    if(!master&&h.kind==GROUP_KEY&&h.id==lastId&&h.id==corrections::remoteBoot&&
       h.count==bootId&&e.length==sizeof(groupKey)){
        memcpy(groupKey,e.tag,sizeof(groupKey));groupBase=h.id;groupId=h.seq;
        sendFrame(frame(GROUP_READY,bootId,groupId,h.id));
    }else if(master&&h.kind==GROUP_READY&&h.count==bootId&&h.id==receiverId(e.slot)&&h.seq==groupId){
        ackBoot[e.slot]=h.id;
    }
}
// Header is authenticated, including kind, frame number, offset and length.
// No retries of the same fragment under this nonce (its age would change).
bool groupCipher(const Header& h,const uint8_t* input,uint8_t* output,unsigned n,uint8_t* tag,bool seal){
    if(!groupId||!encrypted||wifi||n<3||n>214||
       (h.kind!=RT_CORRECTION&&h.kind!=RT_SIM))return false;
    uint32_t nonce[3]={groupId,h.seq,h.count};
    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    int rc=mbedtls_gcm_setkey(&gcm,MBEDTLS_CIPHER_ID_AES,groupKey,256);
    if(!rc){
        if(seal)rc=mbedtls_gcm_crypt_and_tag(&gcm,MBEDTLS_GCM_ENCRYPT,n,(uint8_t*)nonce,sizeof(nonce),
            (const uint8_t*)&h,sizeof(h),input,output,16,tag);
        else rc=mbedtls_gcm_auth_decrypt(&gcm,n,(uint8_t*)nonce,sizeof(nonce),
            (const uint8_t*)&h,sizeof(h),tag,16,input,output);
    }
    mbedtls_gcm_free(&gcm);
    return rc==0;
}
void groupRx(Event& e){
    if(master||wifi||!encrypted||e.h.id!=groupBase||e.h.id!=lastId||e.length<19)return;
    uint8_t plain[214];
    if(!groupCipher(e.h,e.tag+16,plain,e.length-16,e.tag,false))return;
    e.length-=16;memcpy(e.tag,plain,e.length);
    lights::received();correctionEvent(e);
}
bool groupSend(Header h,unsigned len,const uint8_t* data){
    if(!groupReady||!oneCopy||!mask||!encrypted||wifi||broadScan())return false;
    Packet p{};p.h=h;
    if(!groupCipher(h,data,p.bytes+16,len,p.bytes,true))return false;
    if(!sendNow(all,(const uint8_t*)&p,sizeof(Header)+len+16))return false;
    broadcasts++;return true;
}
void initGroup(){
    if(!master||!mask)return;
    esp_now_peer_info_t p{};memcpy(p.peer_addr,all,6);p.ifidx=WIFI_IF_STA;
    if(esp_now_add_peer(&p)!=ESP_OK)return;
    oneCopy=prefs.getBool("rtcmGroup",true);
    rotateGroup();
}
