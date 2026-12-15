#pragma once
#include <esp_https_server.h>
#include <mbedtls/ssl.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
extern "C" {
#include <mbedtls/constant_time.h>
}
#include "management_key.h"

namespace management {
using Handler=esp_err_t (*)(httpd_req_t*);
inline esp_err_t guard(httpd_req_t *r){
    char auth[sizeof(dashAuth)]{};
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Content-Type-Options","nosniff");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    if(httpd_req_get_hdr_value_len(r,"Authorization")!=sizeof(dashAuth)-1 ||
       httpd_req_get_hdr_value_str(r,"Authorization",auth,sizeof(auth))!=ESP_OK ||
       mbedtls_ct_memcmp(auth,dashAuth,sizeof(auth))){
        httpd_resp_set_status(r,"401 Unauthorized");
        httpd_resp_set_hdr(r,"WWW-Authenticate","Basic realm=\"RangePair\", charset=\"UTF-8\"");
        httpd_resp_set_hdr(r,"Connection","close");
        httpd_resp_sendstr(r,"Dashboard login required.");
        return ESP_FAIL; // never reuse a session with an unread POST body
    }
    return reinterpret_cast<Handler>(r->user_ctx)(r);
}

template<size_t N>
bool start(httpd_handle_t* handle,httpd_uri_t (&routes)[N]){
    httpd_ssl_config_t cfg=HTTPD_SSL_CONFIG_DEFAULT();
    cfg.httpd.max_uri_handlers=N;
    cfg.httpd.stack_size=12288;
    cfg.httpd.lru_purge_enable=true;
    // Each TLS session needs two contiguous 16 KiB buffers. Evict the
    // previous idle client before accepting a new handshake.
    cfg.httpd.max_open_sockets=buffers::tlsSlots();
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
    return true;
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
