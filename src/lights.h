// All RMT and LEDC writes happen in the Arduino loop.
namespace lights {
using namespace indicator;
#if RANGE_N16R8
Config config{50,48,Ping,Signal,0};
#else
Config config{50,0,Ping,Off,0};
#endif
#if RANGE_N16R8
Overlay overlay{50,1};
#else
Overlay overlay{50,0};
#endif
Overlay remoteOverlay{};
Flash flash;
void received(){if(overlay.mode==2)flash.trigger(millis());}
Gga gga;
Report remote{};
uint32_t rgbLast=UINT32_MAX,confirmed=0,activity=0,testStart=0,msmAt=0,dataAt=0;
int signalDb=0,msm=-1;
bool benchmarkActive=false,refreshPwm=false,testing=false,traffic=false,data=false,forced=false;
uint32_t overrideUntil=0;
Report report();
void draw();
void ping(int db){
    confirmed=millis();signalDb=db;
    if(overlay.mode==1||overlay.mode==4||overlay.mode==5)flash.trigger(confirmed);
    ledUntil=confirmed+120;ledOn=true;
    draw();
}
bool available(uint8_t pin){
    return !pin||(pinAllowed(pin)&&pin!=gpsRx&&pin!=gpsTx&&pin!=ledPin);
}
void writePixel(uint32_t color,unsigned level=0){
    if(!config.pin)return;
    static constexpr decltype(LED_COLOR_ORDER_RGB) orders[]={
        LED_COLOR_ORDER_GRB,LED_COLOR_ORDER_RGB,LED_COLOR_ORDER_RBG,
        LED_COLOR_ORDER_GBR,LED_COLOR_ORDER_BRG,LED_COLOR_ORDER_BGR};
    uint8_t r=scale(color>>16,level),g=scale(color>>8,level),b=scale(color,level);
    uint32_t value=(r<<16)|(g<<8)|b;
    if(rgbLast==value)return;
    rgbLedWriteOrdered(config.pin,orders[config.order],r,g,b);
    rgbLast=value;
}
// One NVS record keeps UART, PWM and RGB assignments consistent on power loss.
struct Hardware {
    PinMap pins;
    uint8_t schema;
    Config pixel;
    Overlay extra;
    bool valid() const {
        auto p=pixel.pin;
        return schema==2&&extra.valid()&&pins.valid()&&pixel.valid()&&
               (!p||(pinAllowed(p)&&pins.rx!=p&&pins.tx!=p&&pins.led!=p));
    }
};
PinMap currentPins(){return {uint8_t(gpsRx),uint8_t(gpsTx),uint8_t(ledPin)};}
bool install(Config next,bool save,PinMap pins=currentPins(),Overlay extra=overlay){
    Hardware hardware{pins,2,next,extra};
    if(!hardware.valid())return false;
    bool move=next.pin!=config.pin;
    auto release=[](unsigned pin){rmtDeinit(pin);gpio_reset_pin(gpio_num_t(pin));};
    if(next.pin&&(move||!save)&&!rmtInit(next.pin,RMT_TX_MODE,RMT_MEM_NUM_BLOCKS_1,10000000))return false;
    if(save&&prefs.putBytes("hardware",&hardware,sizeof(hardware))!=sizeof(hardware)){
        if(move&&next.pin)release(next.pin);
        return false;
    }
    if(move&&config.pin){writePixel(0);release(config.pin);}
    config=next;overlay=extra;flash={};rgbLast=UINT32_MAX;testing=false;
    // Do not send a black frame immediately before the new colour.
    // Adjacent WS2812 frames need a low reset interval between them.
    if(!save)writePixel(0);
    return true;
}
void load(){
    Hardware h{};
    const auto size=prefs.getBytesLength("hardware");
    constexpr auto oldSize=offsetof(Hardware,extra);
    static_assert(oldSize==10);
    if((size==oldSize||size==sizeof(h))&&prefs.getBytes("hardware",&h,size)==size){
        if(size==oldSize&&h.schema==1){h.schema=2;h.extra={50,0};}
        else if(size!=sizeof(h))h.schema=0;
    }
    if(h.valid()){
        overlay=h.extra;config=h.pixel;gpsRx=h.pins.rx;gpsTx=h.pins.tx;ledPin=h.pins.led;return;
    }
    // Upgrade pre-v6.15 wiring without writing or resetting user settings.
    PinMap pins{};
    if(prefs.getBytesLength("pins")==sizeof(pins)&&prefs.getBytes("pins",&pins,sizeof(pins))==sizeof(pins)&&pins.valid()){
        gpsRx=pins.rx;gpsTx=pins.tx;ledPin=pins.led;
    }
    Config saved{};
    if(prefs.getBytesLength("lights")==sizeof(saved)&&prefs.getBytes("lights",&saved,sizeof(saved))==sizeof(saved)&&saved.valid()){config=saved;overlay.mode=0;}
}
void begin(){
    if(!install(config,false)){config.pin=0;logLineUSB("RGB disabled: check pins or RMT");}
}
void test(){testStart=millis();testing=true;draw();}
void draw(){
    uint32_t now=millis();
    static uint32_t packets=0,priorRx=0,priorTx=0,rxAt=0,txAt=0;
    uint32_t rx=ipRx.load(),tx=ipTx.load(),count=rx+tx;
    if(rx!=priorRx){rxAt=now;priorRx=rx;}
    if(tx!=priorTx){txAt=now;priorTx=tx;}
    bool incoming=tunnelActive&&rx&&now-rxAt<140;
    bool outgoing=tunnelActive&&tx&&now-txAt<140;
    uint32_t direction=incoming?(outgoing?white:cyan):outgoing?blue:0;
    if(count!=packets){traffic=true;activity=now;packets=count;}
    if(now-activity>=140||!tunnelActive)traffic=false;
    if(now-testStart>=3000)testing=false;
    if(ledOn&&due(ledUntil))ledOn=false;
    if(forced&&due(overrideUntil))forced=false;
    Report r=report();
    bool on=testing||forced||lit(render(config.pwm,r,ledOn,traffic),now);
    static unsigned last=UINT32_MAX;
    unsigned duty=on?ledDuty():0;
    if(refreshPwm||last!=duty){refreshPwm=false;ledcWrite(ledPin,duty);last=duty;}
    if(config.pin){
        if(updating()){writePixel(updateColor(now),config.level);return;}
        uint32_t color=pixel(config.rgb,r,ledOn,traffic,direction,now);
        if(testing)color=now-testStart<1000?red:now-testStart<2000?green:0x0000ff;
        uint32_t over=accent(overlay.mode,r,flash.lit(now),direction,now);
        if(over&&overlay.level&&!testing){
            if(over==white&&color==white&&overlay.mode!=6)over=cyan;
            writePixel(over,overlay.level);
        }else writePixel(color,config.level);
    }
}
}
void pulse(unsigned ms=120){
    if(ms==3000){lights::test();return;}
    if(!brightness)return;
    lights::overrideUntil=millis()+ms;lights::forced=true;
    lights::draw();
}
bool saveBrightness(uint32_t value){
    if(value>1000)return false;
    if(value!=brightness&&prefs.putUShort("lamp",value)!=2)return false;
    brightness=value;
    pulse(450);lights::draw();return true;
}
void tickLed(){UsbLan::tick(usbBridge);lights::draw();}
