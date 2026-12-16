void correctionsIn(const uint8_t* bytes,unsigned size,bool sim){
    for(int i=0;i<extra;i++)if(used(i)){
        auto& a=list[i];
        if(!a.ready()){a.expired++;continue;}
        if(a.depth==24){a.head=(a.head+1)%24;a.depth--;a.expired++;}
        auto& f=a.queue[(a.head+a.depth++)%24];
        f.born=millis();f.number=++a.serial;f.len=size;f.sim=sim;f.pos=f.tries=0;
        memcpy(f.data,bytes,size);
    }
}
bool transmitCorrection(){
    static unsigned turn=0;
    for(int k=0;k<=extra;k++){
        unsigned slot=turn;turn=(turn+1)%(extra+1);
        if(!slot){if(corrections::sendSlice())return true;continue;}
        if(!used(slot-1))continue;
        auto& a=list[slot-1];
        if(!a.depth)continue;
        auto& f=a.queue[a.head];
        uint32_t age=millis()-f.born;
        if(a.ready()&&age<=corrections::maxAge){
            unsigned n=std::min(corrections::fragment,unsigned(f.len-f.pos));
            uint8_t bytes[corrections::fragment+2]={uint8_t(age),uint8_t(age>>8)};
            memcpy(bytes+2,f.data+f.pos,n);
            if(sendFrame(frame(f.sim?RT_SIM:RT_CORRECTION,bootId,f.number,(uint32_t(f.pos)<<16)|f.len),n+2,bytes,slot)){
                f.pos+=n;f.tries=0;if(f.pos<f.len)return true;
            }else if(++f.tries<3)return true;
            else a.expired++;
        }else a.expired++;
        a.head=(a.head+1)%24;a.depth--;return true;
    }
    return false;
}
