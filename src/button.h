// BOOT is active low. Complete a gesture on release, so rebooting never
// starts with the strap held low. Ignore presses that span a busy period.
struct BootHold {
    enum Event {None,Short,Armed,Reset};
    bool down=false,armed=false,blocked=false;
    uint32_t start=0;
    Event sample(bool pressed,bool busy,uint32_t now){
        if(busy||blocked){
            blocked=pressed;armed=down=false;
            return None;
        }
        if(pressed){
            if(!down){start=now;down=true;}
            if(!armed&&now-start>=10000){armed=true;return Armed;}
            return None;
        }
        if(!down)return None;
        down=false;armed=false;
        if(now-start>=10000)return Reset;
        return now-start>=2000&&now-start<5000?Short:None;
    }
};
inline bool checkButtonTiming(){
    BootHold button;
    using B=BootHold;
    button.sample(true,false,0);
    if(button.sample(false,false,1900)!=B::None)return false;
    button.sample(true,false,2000);
    if(button.sample(false,false,4000)!=B::Short)return false;
    button.sample(true,false,5000);
    if(button.sample(false,false,14999)!=B::None)return false;
    button.sample(true,false,15000);
    if(button.sample(true,false,25000)!=B::Armed)return false;
    if(button.sample(false,false,25001)!=B::Reset)return false;
    button.sample(true,true,30000);
    button.sample(true,false,42000);
    return button.sample(false,false,42010)==B::None;
}
