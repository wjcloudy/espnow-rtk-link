#pragma once

// Only the two octal PSRAM profiles may opt into the larger queues.
// All capacities stay at the standard values if PSRAM cannot be reserved.
namespace buffers {
#if RANGE_N16R8
inline bool expanded=false;
#else
inline constexpr bool expanded=false;
#endif
inline unsigned ipSlots(){return expanded ? 24 : 6;}
inline unsigned gpsSlots(){return expanded ? 12 : 4;}
inline unsigned radioSlots(){return expanded ? 24 : 8;}
inline unsigned tlsSlots(){
#if RANGE_N16R8
    // mbedTLS still uses internal memory for both 16 KiB record buffers.
    if(expanded && heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=160*1024 &&
       heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=80*1024)return 2;
#endif
    return 1;
}
}

#ifndef RANGE_USB_NCM
#define RANGE_USB_NCM 0
#endif
#if RANGE_USB_NCM && !CONFIG_IDF_TARGET_ESP32S3
#error Native Ethernet requires the ESP32-S3 USB OTG peripheral
#endif

#if CONFIG_IDF_TARGET_ESP32C3
constexpr int bootPin=9;
int gpsRx=4,gpsTx=5;
constexpr uart_port_t gpsPort=UART_NUM_1;
#define RP_TARGET "c3"
#define RP_MAGIC "RPC3"
#else
constexpr int bootPin=0;
int gpsRx=16,gpsTx=17;
constexpr uart_port_t gpsPort=UART_NUM_2;
#if RANGE_N16R8 && RANGE_USB_NCM
#define RP_TARGET "s3-n16r8-usb"
#define RP_MAGIC "R16U"
#elif RANGE_N16R8
#define RP_TARGET "s3-n16r8"
#define RP_MAGIC "R16W"
#elif RANGE_USB_NCM
#define RP_TARGET "s3-usb"
#define RP_MAGIC "RPN3"
#elif CONFIG_IDF_TARGET_ESP32S3
#define RP_TARGET "s3"
#define RP_MAGIC "RPS3"
#elif CONFIG_IDF_TARGET_ESP32
#define RP_TARGET "range"
#define RP_MAGIC "RPO1"
#else
#error Define board pins and OTA identity before enabling this target
#endif
#endif
constexpr char boardTag[]="RANGEPAIR_BOARD=" RP_TARGET;
