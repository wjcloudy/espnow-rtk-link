#pragma once
// Logical pins on the DevKit targets. Exclude flash, PSRAM, boot, USB
// and UART0. GPIO2 remains available for the original external LED.
#if CONFIG_IDF_TARGET_ESP32C3
constexpr uint8_t pinProfile=3;
constexpr uint8_t serialPins[]={0,1,3,4,5,6,7,10};
#elif CONFIG_IDF_TARGET_ESP32S3
constexpr uint8_t pinProfile=2;
constexpr uint8_t serialPins[]={1,2,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,21,38,39,40,41,42,47,48};
#else
constexpr uint8_t pinProfile=1;
constexpr uint8_t serialPins[]={4,13,14,16,17,18,19,21,22,23,25,26,27,32,33};
#endif
inline bool pinAllowed(unsigned p,bool rx=false){
    for(auto n:serialPins)if(n==p)return true;
    return pinProfile==1&&rx&&(p==34||p==35||p==36||p==39);
}
struct PinMap {
    uint8_t rx,tx,led;
    bool valid() const {
        return rx!=tx&&rx!=led&&tx!=led&&pinAllowed(rx,true)&&pinAllowed(tx)&&(led==2||pinAllowed(led));
    }
};
// Fixed GPS/PWM wiring for each family. RGB is a choice of board revision.
inline bool boardPreset(PinMap p,unsigned rgb){
    return p.rx==(pinProfile==3?4:16)&&p.tx==(pinProfile==3?5:17)&&p.led==2&&
           (!rgb||(pinProfile==2&&(rgb==38||rgb==48)));
}
