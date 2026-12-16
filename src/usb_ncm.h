#pragma once
#if RANGE_USB_NCM
#include <USB.h>
#include <USBCDC.h>
#include <esp32-hal-tinyusb.h>
#include <tusb.h>
#include <class/net/ncm.h>
#include <device/usbd_pvt.h>
#include <lwip/etharp.h>
#include "usb_routes.h"
extern "C" {
#include <dhcpserver/dhcpserver.h>
}
#if !CFG_TUD_NCM
#error Select an Arduino core with TinyUSB CDC-NCM enabled
#endif

// One local Ethernet segment per board. Only the remote /24 uses the radio.
namespace UsbLan {
// CDC and NCM share the OTG connector. The UART0 bridge stays independent.
static uint8_t ncmInterface=0xff;
static bool baseSide=false;
static USBCDC serial;
// A CDC host may assert DTR alone. Arduino's bool conversion needs RTS too.
inline bool terminal(){return tud_cdc_connected();}
void prepare(){
    serial.setRxBufferSize(4096);
    serial.setTxTimeoutMs(10);
    serial.enableReboot(false);
    serial.begin(115200);
}
bool serialOnly(bool base){
    USB.productName(base?"RangePair Base Serial":"RangePair Rover Serial");
    return USB.begin();
}
constexpr uint16_t frameSize=1514;
struct Frame {uint16_t len;uint8_t bytes[frameSize];};
static netif lan{};
static dhcps_t* leases=nullptr;
static QueueHandle_t frames=nullptr;
static std::atomic<bool> pending{false};
static char host[13];
static uint8_t device[6];
// With power on the UART connector, unplugging OTG can leave the last
// USB configuration mounted. Suspend clears readiness without a bus reset.
bool hostDetected(){return tud_ready();}
bool mounted(){return frames && hostDetected();}

uint16_t descriptor(uint8_t* out,uint8_t* itf){
    ncmInterface=*itf;
    uint8_t label=tinyusb_add_string_descriptor("RangePair Ethernet");
    uint8_t mac=tinyusb_add_string_descriptor(host);
    uint8_t io=tinyusb_get_free_duplex_endpoint();
    uint8_t notify=tinyusb_get_free_in_endpoint();
    if(!label||!mac||!io||!notify)return 0;
    const uint8_t desc[]={TUD_CDC_NCM_DESCRIPTOR(*itf,label,mac,uint8_t(0x80|notify),
        16,io,uint8_t(0x80|io),64,frameSize,16,0)};
    static_assert(sizeof(desc)==TUD_CDC_NCM_DESC_LEN);
    memcpy(out,desc,sizeof(desc));*itf+=2;
    return sizeof(desc);
}

// lwIP owns this producer under the TCP/IP lock. Never retain its pbuf.
err_t sendFrame(netif*,pbuf* packet){
    if(!mounted()||packet->tot_len>frameSize)return ERR_IF;
    static Frame copy;
    copy.len=packet->tot_len;
    if(pbuf_copy_partial(packet,copy.bytes,copy.len,0)!=copy.len)return ERR_BUF;
    return xQueueSend(frames,&copy,0)==pdTRUE?ERR_OK:ERR_MEM;
}
// Run TinyUSB transfers on the device task, without blocking lwIP.
void pump(void*){
    static Frame frame;
    if(tud_ready() && xQueuePeek(frames,&frame,0) &&
       tud_network_can_xmit(frame.len) && xQueueReceive(frames,&frame,0))
        tud_network_xmit(frame.bytes,frame.len);
    pending=false;
}
// USB hosts retain a local-only DHCP lease across tunnel changes. A
// delayed soft detach gives the browser time to receive the command reply.
// Do not interrupt an open CDC console or a GNSS serial session.
static std::atomic<uint32_t> resolver{0};
static uint32_t refreshAt=0;
static bool detached=false;
void setResolver(uint32_t value){
    if(!frames||baseSide||resolver.exchange(value)==value)return;
    if(!detached)refreshAt=mounted()?(millis()+1800u)|1u:0;
}
void tick(bool bridge){
    if(refreshAt&&int32_t(millis()-refreshAt)>=0){
        refreshAt=0;
        if(detached){tud_connect();detached=false;}
        else if(mounted()&&!terminal()&&!bridge){
            tud_disconnect();detached=true;refreshAt=(millis()+600u)|1u;
        }
    }
    if(!frames||pending||!uxQueueMessagesWaiting(frames))return;
    if(!mounted()){xQueueReset(frames);return;}
    pending=true;
    usbd_defer_func(pump,nullptr,false);
}
err_t init(netif* n){
    n->name[0]='u';n->name[1]='s';
    n->hwaddr_len=6;memcpy(n->hwaddr,device,6);
    n->mtu=1500;
    n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_ETHERNET;
    n->output=etharp_output;n->linkoutput=sendFrame;
    return ERR_OK;
}
bool begin(bool base,const uint8_t* sta){
    baseSide=base;
    memcpy(device,sta,6);device[0]|=2;device[5]^=0x80;
    snprintf(host,sizeof(host),"%02X%02X%02X%02X%02X%02X",
        device[0],sta[1],sta[2],sta[3],sta[4],sta[5]^0x40);
    USB.productName(base?"RangePair Base Serial + Ethernet":"RangePair Rover Serial + Ethernet");
    // Match Espressif's TinyUSB default for one CDC and NCM. Arduino's
    // 1001:MI_02 is also the hardware USB-JTAG interface on these boards.
    USB.PID(0x4001);
    USB.serialNumber(host);
    if(tinyusb_enable_interface(USB_INTERFACE_CUSTOM,TUD_CDC_NCM_DESC_LEN,descriptor)!=ESP_OK)return false;
    frames=xQueueCreate(4,sizeof(Frame));
    if(!frames)return false;
    ip4_addr_t ip,mask,gw;
    IP4_ADDR(&ip,192,168,(base?5:roverNet),1);
    IP4_ADDR(&mask,255,255,255,0);gw=ip; // Advertise this board as the route to the remote subnet.
    LOCK_TCPIP_CORE();
    bool added=netif_add(&lan,&ip,&mask,&gw,nullptr,init,tcpip_input)!=nullptr;
    if(added){netif_set_up(&lan);netif_set_link_up(&lan);leases=dhcps_new();}
    // ESP-IDF calls this hook unconditionally after sending a DHCP ACK.
    // This raw lwIP netif has no esp_netif event dispatcher to notify.
    auto assigned=[](void*,uint8_t*,uint8_t*){};
    bool serving=leases&&dhcps_set_new_lease_cb(leases,assigned,nullptr)==ERR_OK&&
                 dhcps_start(leases,&lan,ip)==ERR_OK;
    UNLOCK_TCPIP_CORE();
    if(serving&&USB.begin())return true;
    LOCK_TCPIP_CORE();
    if(serving)dhcps_stop(leases,&lan);
    if(leases){dhcps_delete(leases);leases=nullptr;}
    if(added){netif_set_down(&lan);netif_remove(&lan);}
    UNLOCK_TCPIP_CORE();
    vQueueDelete(frames);frames=nullptr;return false;
}
}
// Only adjust the USB DHCP server's own replies before lwIP computes
// checksums. Never take the host default route on a local-only link.
extern "C" err_t __real_udp_sendto(udp_pcb*,pbuf*,const ip_addr_t*,uint16_t);
extern "C" err_t __wrap_udp_sendto(udp_pcb* pcb,pbuf* p,const ip_addr_t* dest,uint16_t port){
    if(port==68&&pcb&&pcb->local_port==67&&UsbLan::leases&&p){
        if(p->len!=p->tot_len||!usb_routes::configure(static_cast<uint8_t*>(p->payload),p->len,UsbLan::baseSide,UsbLan::resolver.load(),roverNet,usbPeerMask.load()))
            return ERR_VAL;
    }
    return __real_udp_sendto(pcb,p,dest,port);
}
// The bundled TinyUSB already pads datagrams to four bytes, but reports
// divisors of one. Windows UsbNcm rejects that response (TinyUSB #3913).
// Use a persistent copy for EP0 and leave all other interfaces untouched.
extern "C" bool __real_tud_control_xfer(uint8_t,const tusb_control_request_t*,void*,uint16_t);
extern "C" bool __wrap_tud_control_xfer(uint8_t port,const tusb_control_request_t* req,void* data,uint16_t len){
    if(req->bmRequestType==0xa1&&req->bRequest==NCM_GET_NTB_PARAMETERS&&
       req->wIndex==UsbLan::ncmInterface&&len==sizeof(ntb_parameters_t)&&data){
        alignas(4) static ntb_parameters_t p;
        memcpy(&p,data,sizeof(p));
        if(p.wNdbInDivisor==1&&p.wNdbOutDivisor==1){
            p.wNdbInDivisor=p.wNdbOutDivisor=4;
            data=&p;
        }
    }
    return __real_tud_control_xfer(port,req,data,len);
}
extern "C" uint16_t tud_network_xmit_cb(uint8_t* dst,void* ref,uint16_t size){
    memcpy(dst,ref,size);return size;
}
extern "C" bool tud_network_recv_cb(const uint8_t* src,uint16_t size){
    if(size>=14&&size<=UsbLan::frameSize){
        pbuf* packet=pbuf_alloc(PBUF_RAW,size,PBUF_RAM);
        if(packet && (pbuf_take(packet,src,size)!=ERR_OK ||
           tcpip_input(packet,&UsbLan::lan)!=ERR_OK))pbuf_free(packet);
    }
    tud_network_recv_renew();
    return true;
}
#else
namespace UsbLan {
inline bool hostDetected(){return false;}
inline bool mounted(){return false;}
inline bool begin(bool,const uint8_t*){return false;}
inline void tick(bool){}
inline void setResolver(uint32_t){}
}
#endif
