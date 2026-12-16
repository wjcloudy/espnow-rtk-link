// One packet per slot, no catch-up burst after a scheduling delay.
// At most two four-packet batches may be outstanding. If a progress
// message is lost, allow occasional new data to solicit another one.
struct TestPacer {
    uint32_t floorUs,period,last=0,ack=0,missing=0;
    unsigned clean=0;
    explicit TestPacer(unsigned bytes,unsigned kbps):
        floorUs(kbps?(bytes*8000u+kbps-1)/kbps:0),period(floorUs){}
    bool ready(uint32_t now,uint32_t sent) const {
        if(!sent)return true;
        return now-last>=period&&(sent-ack<8||now-last>=16000);
    }
    void slow(){
        uint32_t next=period+period/5+120;
        period=next>10000?std::max<uint32_t>(floorUs,10000u):next;clean=0;
    }
    void progress(uint32_t seq,uint32_t delivered,uint32_t sent){
        if(seq<=ack||seq>sent||delivered>seq||seq-delivered<missing)return;
        ack=seq;
        if(seq-delivered>missing){missing=seq-delivered;slow();}
        else if(++clean>=24){
            clean=0;period-=std::min(period-floorUs,period/20+25);
        }
    }
    static bool passes(uint32_t sent,uint32_t delivered){
        return sent&&delivered<=sent&&uint64_t(sent-delivered)*1000<sent;
    }
};
