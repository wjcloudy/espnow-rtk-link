// All RMT and LEDC writes happen in the Arduino loop.
namespace lights {
using namespace indicator;
#if RANGE_N16R8
Config config{50,48,Ping,Signal,0};
#else
Config config{50,0,Ping,Off,0};
#endif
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
    ledUntil=confirmed+120;ledOn=true;
    draw();
}
bool available(uint8_t pin){
    return !pin||(pinAllowed(pin)&&pin!=gpsRx&&pin!=gpsTx&&pin!=ledPin);
}
void writePixel(uint32_t color){
    if(!config.pin||rgbLast==color)return;
    auto level=config.level;
    rgbLedWriteOrdered(config.pin,config.order?LED_COLOR_ORDER_RGB:LED_COLOR_ORDER_GRB,
        scale(color>>16,level),scale(color>>8,level),scale(color,level));
    rgbLast=color;
}
// One NVS record keeps UART, PWM and RGB assignments consistent on power loss.
struct Hardware {
    PinMap pins;
    uint8_t schema;
    Config pixel;
    bool valid() const {
        auto p=pixel.pin;
        return schema==1&&pins.valid()&&pixel.valid()&&
               (!p||(pinAllowed(p)&&pins.rx!=p&&pins.tx!=p&&pins.led!=p));
    }
};
PinMap currentPins(){return {uint8_t(gpsRx),uint8_t(gpsTx),uint8_t(ledPin)};}
bool install(Config next,bool save,PinMap pins=currentPins()){
    Hardware hardware{pins,1,next};
    if(!hardware.valid())return false;
    bool move=next.pin!=config.pin;
    auto release=[](unsigned pin){rmtDeinit(pin);gpio_reset_pin(gpio_num_t(pin));};
    if(next.pin&&(move||!save)&&!rmtInit(next.pin,RMT_TX_MODE,RMT_MEM_NUM_BLOCKS_1,10000000))return false;
    if(save&&prefs.putBytes("hardware",&hardware,sizeof(hardware))!=sizeof(hardware)){
        if(move&&next.pin)release(next.pin);
        return false;
    }
    if(move&&config.pin){writePixel(0);release(config.pin);}
    config=next;rgbLast=UINT32_MAX;testing=false;
    // Do not send a black frame immediately before the new colour.
    // Adjacent WS2812 frames need a low reset interval between them.
    if(!save)writePixel(0);
    return true;
}
void load(){
    Hardware h{};
    if(prefs.getBytesLength("hardware")==sizeof(h)&&prefs.getBytes("hardware",&h,sizeof(h))==sizeof(h)&&h.valid()){
        config=h.pixel;gpsRx=h.pins.rx;gpsTx=h.pins.tx;ledPin=h.pins.led;return;
    }
    // Upgrade pre-v6.15 wiring without writing or resetting user settings.
    PinMap pins{};
    if(prefs.getBytesLength("pins")==sizeof(pins)&&prefs.getBytes("pins",&pins,sizeof(pins))==sizeof(pins)&&pins.valid()){
        gpsRx=pins.rx;gpsTx=pins.tx;ledPin=pins.led;
    }
    Config saved{};
    if(prefs.getBytesLength("lights")==sizeof(saved)&&prefs.getBytes("lights",&saved,sizeof(saved))==sizeof(saved)&&saved.valid())config=saved;
}
void begin(){
    if(!install(config,false)){config.pin=0;logLineUSB("RGB disabled: check pins or RMT");}
}
void test(){testStart=millis();testing=true;draw();}
void draw(){
    uint32_t now=millis();
    static uint32_t packets=0;
    uint32_t count=ipRx.load()+ipTx.load();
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
        uint32_t color=render(config.rgb,r,ledOn,traffic).color;
        if(testing)color=now-testStart<1000?red:now-testStart<2000?green:0x0000ff;
        writePixel(color);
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
void tickLed(){UsbLan::tick();lights::draw();}
