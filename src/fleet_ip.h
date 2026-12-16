bool queuedIP(){
    for(int i=0;i<extra;i++)if(used(i)&&(list[i].tx||uxQueueMessagesWaiting(list[i].ip)))return true;
    return false;
}
bool sendNext(){
    static unsigned turn=0;
    for(int k=0;k<=extra;k++){
        unsigned slot=turn;turn=(turn+1)%(extra+1);
        if(!slot){if(outgoing||uxQueueMessagesWaiting(ipQueue)){sendIP();return true;}continue;}
        if(!used(slot-1))continue;
        auto& a=list[slot-1];
        if(!a.tx){
            if(!xQueueReceive(a.ip,&a.tx,0))continue;
            a.pkt++;a.offset=0;a.failures=0;
        }
        unsigned len=std::min(unsigned(SLICE),unsigned(a.tx->size-a.offset));
        if(a.active()&&sendFrame(frame(RP_IP_FRAGMENT,a.pkt,a.offset,a.tx->size),len,a.tx->bytes+a.offset,slot)){
            a.offset+=len;a.failures=0;
            if(a.offset<a.tx->size)return true;
            a.txCount++;ipTx++;
        }else if(a.active()&&++a.failures<3)return true;
        else {a.loss++;ipDrops++;}
        free(a.tx);a.tx=nullptr;return true;
    }
    return false;
}
