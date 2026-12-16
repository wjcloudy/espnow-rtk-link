#pragma once
#include <stddef.h>

namespace tlsBudget {
// Leave the small allocations, key material and crypto contexts with
// ESP-IDF. Full-size TLS input and output records are just over 16 KiB.
constexpr bool record(size_t count,size_t bytes){
    return count==1&&bytes>=16384&&bytes<=18432;
}
constexpr unsigned slots(bool expanded,size_t internal,size_t largest,size_t external){
    // The HTTP server runs one handshake at a time. Budget the internal
    // stack and handshake scratch separately from PSRAM record storage.
    if(!expanded||largest<24*1024||external<256*1024)return 1;
    // HTTPD evicts before it knows whether a handshake will succeed.
    // Leave room for a speculative browser connection alongside four
    // open tabs. Keep the remaining sockets available to routed services.
    return internal>=112*1024?5:internal>=88*1024?2:1;
}
}
