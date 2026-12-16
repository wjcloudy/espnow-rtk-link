#pragma once
#include "tls_budget.h"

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
#if RANGE_N16R8
inline std::atomic<unsigned> tlsRecords{0},tlsFallbacks{0};
#endif
inline unsigned tlsSlots(){
#if RANGE_N16R8
    constexpr auto ram=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    return tlsBudget::slots(expanded,heap_caps_get_free_size(ram),
        heap_caps_get_largest_free_block(ram),heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#else
    return 1;
#endif
}
}

#if RANGE_N16R8
// Only this profile links the wrapper. ESP-IDF's paired free function
// calls heap_caps_free, which accepts allocations from either heap.
extern "C" void *__real_esp_mbedtls_mem_calloc(size_t,size_t);
extern "C" void *__wrap_esp_mbedtls_mem_calloc(size_t n,size_t size){
    if(buffers::expanded&&tlsBudget::record(n,size)){
        if(void* p=heap_caps_calloc(n,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)){
            ++buffers::tlsRecords;
            return p;
        }
        ++buffers::tlsFallbacks;
    }
    return __real_esp_mbedtls_mem_calloc(n,size);
}
#endif

#ifndef RANGE_USB_NCM
#define RANGE_USB_NCM 0
#endif
#if RANGE_USB_NCM && !CONFIG_IDF_TARGET_ESP32S3
#error Native Ethernet requires the ESP32-S3 USB OTG peripheral
#endif

constexpr int bootPin=0;
int gpsRx=16,gpsTx=17;
constexpr uart_port_t gpsPort=UART_NUM_2;
#if RANGE_N16R8
#define RP_TARGET "s3-n16r8"
#define RP_MAGIC "R16W"
#elif CONFIG_IDF_TARGET_ESP32S3
#define RP_TARGET "s3"
#define RP_MAGIC "RPS3"
#elif CONFIG_IDF_TARGET_ESP32
#define RP_TARGET "range"
#define RP_MAGIC "RPO1"
#else
#error Define board pins and OTA identity before enabling this target
#endif
constexpr char boardTag[]="RANGEPAIR_BOARD=" RP_TARGET;
