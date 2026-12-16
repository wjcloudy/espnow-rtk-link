#pragma once
#include <esp_https_server.h>
#include <mbedtls/ssl.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include "management_key.h"
#include "redirect.h"
#include <mbedtls/base64.h>

namespace management {
using Handler=esp_err_t (*)(httpd_req_t*);
static char device[45];
static uint8_t expected[32];
static bool initial;
inline void digest(const char* auth,uint8_t* hash){
    uint8_t buffer[32+100];
    memcpy(buffer,dashPin,32);
    memcpy(buffer+32,auth,strlen(auth));
    mbedtls_sha256(buffer,32+strlen(auth),hash,0);
}
inline void password(const char* pass,uint8_t* hash){
    char raw[70],basic[104]="Basic ";
    size_t n=snprintf(raw,sizeof(raw),"admin:%s",pass),written;
    mbedtls_base64_encode((uint8_t*)basic+6,sizeof(basic)-6,&written,(uint8_t*)raw,n);
    digest(basic,hash);
}
inline void machineKey(const uint8_t *secret){
    const char purpose[]="RangePair paired HTTPS v1";
    uint8_t token[32];size_t n;
    ESP_ERROR_CHECK(mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
        secret,32,(const uint8_t*)purpose,sizeof(purpose)-1,token));
    ESP_ERROR_CHECK(mbedtls_base64_encode((uint8_t*)device,sizeof(device),&n,token,32));
}
inline bool browser(httpd_req_t *r){
    char auth[100];uint8_t hash[32];
    if(httpd_req_get_hdr_value_str(r,"Authorization",auth,sizeof(auth))!=ESP_OK ||
       httpd_req_get_hdr_value_len(r,"Authorization")!=strlen(auth))return false;
    digest(auth,hash);
    return !mbedtls_ct_memcmp(hash,expected,sizeof(hash));
}
#if RANGE_USB_NCM
static uint32_t homeIP,homeMask;
static std::atomic<bool> localBase{false},airAccess{false};
inline uint32_t socketIP(int fd,bool remote){
    sockaddr_storage addr{};socklen_t len=sizeof(addr);
    auto* p=reinterpret_cast<sockaddr*>(&addr);
    if(remote?getpeername(fd,p,&len):getsockname(fd,p,&len))return 0;
    if(addr.ss_family==AF_INET)return reinterpret_cast<sockaddr_in*>(&addr)->sin_addr.s_addr;
#if LWIP_IPV6
    if(addr.ss_family==AF_INET6){
        auto* v=&reinterpret_cast<sockaddr_in6*>(&addr)->sin6_addr;
        if(IN6_IS_ADDR_V4MAPPED(v)){
            uint32_t ip;memcpy(&ip,v->s6_addr+12,4);return ip;
        }
    }
#endif
    return 0;
}
#endif
#if RANGE_N16R8
// An optional second listener. Never accept the paired application token
// over HTTP, or serve setup, credential changes or firmware on this port.
inline httpd_handle_t plain=nullptr;
inline std::atomic<bool> plainWanted{false},plainReady{false};
inline bool cleartext(httpd_req_t* r){return r->handle==plain;}
inline bool directPlain(int fd){
    const uint32_t peer=socketIP(fd,true),local=socketIP(fd,false);
    if(!peer||!local)return false;
    if(homeIP&&local==homeIP)return homeMask&&!((peer^homeIP)&homeMask);
    const uint32_t net=0xc0a800u+((localBase||homeIP)?5:roverNet);
    return ntohl(local)==((net<<8)|1u)&&(ntohl(peer)>>8)==net;
}
#else
inline bool cleartext(httpd_req_t*){return false;}
#endif
inline esp_err_t guard(httpd_req_t *r){
#if RANGE_N16R8
    if(cleartext(r)&&(!plainReady||!directPlain(httpd_req_to_sockfd(r))))return ESP_FAIL;
#endif
#if RANGE_USB_NCM
    if(homeIP||localBase){
        int fd=httpd_req_to_sockfd(r);
        uint32_t peerIP=socketIP(fd,true);
        uint32_t local=socketIP(fd,false);
        bool home=homeIP&&homeMask&&local==homeIP&&peerIP&&!((peerIP^homeIP)&homeMask);
        bool lan=false;
#if RANGE_N16R8
        // Local S3 console is independent of the opt-in home subnet listener.
        uint32_t net=ntohl(peerIP)>>8;
        lan=localBase&&ntohl(local)==0xc0a80501u&&
            (net==0xc0a805u||(airAccess&&fieldNet(net)));
#endif
        if(!home&&!lan)return ESP_FAIL;
    }
#endif
    char key[sizeof(device)]{};
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    bool paired=!cleartext(r)&&httpd_req_get_hdr_value_str(r,"X-RangePair-Device",key,sizeof(key))==ESP_OK &&
        !mbedtls_ct_memcmp(device,key,sizeof(key));
    if(!paired&&!browser(r)){
        httpd_resp_set_status(r,"401 Unauthorized");
        httpd_resp_set_hdr(r,"WWW-Authenticate","Basic realm=\"RangePair\", charset=\"UTF-8\"");
        httpd_resp_set_hdr(r,"Connection","close");
        httpd_resp_sendstr(r,"Dashboard login required.");
        return ESP_FAIL; // never reuse a session with an unread POST body
    }
    return reinterpret_cast<Handler>(r->user_ctx)(r);
}

#if RANGE_N16R8
inline void stopPlain(){
    plainReady=false;
    if(plain){httpd_stop(plain);plain=nullptr;}
}
template<size_t N>
bool startPlain(httpd_uri_t (&routes)[N]){
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
    cfg.ctrl_port=32766;cfg.server_port=80;
    cfg.max_uri_handlers=N;cfg.max_open_sockets=2;cfg.stack_size=12288;
    cfg.lru_purge_enable=true;cfg.recv_wait_timeout=4;cfg.send_wait_timeout=5;
    if(httpd_start(&plain,&cfg)!=ESP_OK)return false;
    for(auto &route:routes){
        const char* path=route.uri;
        if(strcmp(path,"/")&&strcmp(path,"/state")&&strcmp(path,"/cmd")&&
           strcmp(path,"/rtk")&&strcmp(path,"/rtk/state")&&strcmp(path,"/walk.csv")&&
           strcmp(path,"/fleet")&&strcmp(path,"/layout.css"))continue;
        if(httpd_register_uri_handler(plain,&route)!=ESP_OK){stopPlain();return false;}
    }
    plainReady=true;
    return true;
}
inline std::atomic<unsigned> tlsCapacity{0},tlsActive{0},tlsOpened{0};
inline void sessionEvent(esp_https_server_user_cb_arg_t *event){
    if(event->user_cb_state==HTTPD_SSL_USER_CB_SESS_CREATE){
        ++tlsActive;
        ++tlsOpened;
    }else if(event->user_cb_state==HTTPD_SSL_USER_CB_SESS_CLOSE)--tlsActive;
}
#endif

template<size_t N>
bool start(httpd_handle_t* handle,httpd_uri_t (&routes)[N],bool base){
    httpd_ssl_config_t cfg=HTTPD_SSL_CONFIG_DEFAULT();
    cfg.httpd.max_uri_handlers=N;
    cfg.httpd.stack_size=12288;
    cfg.httpd.lru_purge_enable=true;
    // Reserve enough sessions for polling alongside page loads and commands.
    cfg.httpd.max_open_sockets=buffers::tlsSlots();
#if RANGE_N16R8
    bool offerPlain=false;
    if(plainWanted&&buffers::expanded)
        for(auto &route:routes)if(!strcmp(route.uri,"/http-mode"))offerPlain=true;
    // Leave descriptors for Wi-Fi, echo, GNSS and both server control sockets.
    if(offerPlain&&cfg.httpd.max_open_sockets>2)cfg.httpd.max_open_sockets=2;
    cfg.user_cb=sessionEvent;
    tlsCapacity=cfg.httpd.max_open_sockets;
#endif
    cfg.httpd.recv_wait_timeout=5;
    cfg.httpd.send_wait_timeout=5;
    cfg.tls_handshake_timeout_ms=7000;
    cfg.servercert=(const uint8_t*)dashCert;
    cfg.servercert_len=strlen(dashCert)+1;
    cfg.prvtkey_pem=(const uint8_t*)dashKey;
    cfg.prvtkey_len=strlen(dashKey)+1;
    if(httpd_ssl_start(handle,&cfg)!=ESP_OK)return false;
    for(auto &route:routes){
        route.user_ctx=reinterpret_cast<void*>(route.handler);
        route.handler=guard;
        if(httpd_register_uri_handler(*handle,&route)!=ESP_OK){
            httpd_ssl_stop(*handle);*handle=nullptr;return false;
        }
    }
#if RANGE_USB_NCM
#if RANGE_N16R8
    if(offerPlain){
        if(startPlain(routes))return true;
        log_e("HTTP unavailable. HTTPS stays active.");
    }
#endif
    if(homeIP||localBase)return true;
#endif
    // Keep HTTPS reachable even if the optional redirect cannot bind.
    if(!redirector::start(base))log_e("HTTP redirect unavailable");
    return true;
}
inline void stop(httpd_handle_t *handle){
    redirector::stop();
#if RANGE_N16R8
    stopPlain();
#endif
    if(*handle){httpd_ssl_stop(*handle);*handle=nullptr;}
}

// The base has no clock while offline. Verify the exact provisioned leaf
// certificate inside the handshake before any HTTP bytes can be sent.
struct Client {
    mbedtls_ssl_context ssl{};
    mbedtls_ssl_config config{};
    mbedtls_entropy_context entropy{};
    mbedtls_ctr_drbg_context random{};
    static int verify(void*,mbedtls_x509_crt* cert,int depth,uint32_t* flags){
        unsigned char digest[32];
        if(depth || mbedtls_sha256(cert->raw.p,cert->raw.len,digest,0) ||
           mbedtls_ct_memcmp(digest,dashPin,sizeof(digest)))return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
        *flags=0;return 0;
    }
    static int tx(void* arg,const unsigned char* data,size_t n){
        int rc=send(*static_cast<int*>(arg),data,n,0);
        return rc>0?rc:MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    }
    static int rx(void* arg,unsigned char* data,size_t n){
        int rc=recv(*static_cast<int*>(arg),data,n,0);
        return rc>=0?rc:MBEDTLS_ERR_SSL_INTERNAL_ERROR;
    }
    bool connect(int* fd,const uint8_t* expected=dashPin){
        mbedtls_ssl_init(&ssl);mbedtls_ssl_config_init(&config);
        mbedtls_entropy_init(&entropy);mbedtls_ctr_drbg_init(&random);
        if(mbedtls_ctr_drbg_seed(&random,mbedtls_entropy_func,&entropy,nullptr,0) ||
           mbedtls_ssl_config_defaults(&config,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT))return false;
        mbedtls_ssl_conf_rng(&config,mbedtls_ctr_drbg_random,&random);
        mbedtls_ssl_conf_authmode(&config,MBEDTLS_SSL_VERIFY_OPTIONAL);
        mbedtls_ssl_conf_verify(&config,verify,nullptr);
        if(mbedtls_ssl_setup(&ssl,&config))return false;
        mbedtls_ssl_set_bio(&ssl,fd,tx,rx,nullptr);
        if(mbedtls_ssl_handshake(&ssl))return false;
        auto peer=mbedtls_ssl_get_peer_cert(&ssl);
        unsigned char hash[32];
        return peer && !mbedtls_sha256(peer->raw.p,peer->raw.len,hash,0) &&
            !mbedtls_ct_memcmp(hash,expected,sizeof(hash));
    }
    ~Client(){
        mbedtls_ssl_free(&ssl);mbedtls_ssl_config_free(&config);
        mbedtls_ctr_drbg_free(&random);mbedtls_entropy_free(&entropy);
    }
};
}
