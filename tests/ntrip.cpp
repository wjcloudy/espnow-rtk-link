#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
struct Client{char request[1025];};
struct Config {const char* mount;uint8_t proof[32];}cfg{"RTCM",{}};
std::string response;
bool write(Client&,const void* data,size_t len){response.assign((const char*)data,len);return true;}
// Substitute a deterministic verifier. Exercise framing and header handling.
int mbedtls_sha256(const uint8_t* data,size_t n,uint8_t* out,int){
    memset(out,n==4&&!memcmp(data,"demo",4)?0:1,32);return 0;
}
int mbedtls_ct_memcmp(const void* a,const void* b,size_t n){return memcmp(a,b,n);}
#include "../src/ntrip_request.h"
int main(){
    Client c{};
    strcpy(c.request,"GET XRTCM HTTP/1.1\r\nAuthorization: Basic demo\r\n\r\n");
    assert(!handle(c)&&response.find("404 Not Found")!=std::string::npos);
    strcpy(c.request,"GET / HTTP/1.0\r\n\r\n");
    assert(!handle(c)&&response.find("STR;RTCM;")!=std::string::npos&&response.find("ENDSOURCETABLE")!=std::string::npos);
    strcpy(c.request,"GET /RTCM HTTP/1.0\r\nAuthorization: Basic wrong\r\n\r\n");
    assert(!handle(c)&&response.find("401 Unauthorized")!=std::string::npos);
    strcpy(c.request,"GET /wrong HTTP/1.1\r\nAuthorization: Basic demo\r\n\r\n");
    assert(!handle(c)&&response.find("404 Not Found")!=std::string::npos);
    strcpy(c.request,"GET /RTCM HTTP/1.0\r\nAuthorization: Basic demo\r\n\r\n");
    assert(handle(c)&&response=="ICY 200 OK\r\n");
    strcpy(c.request,"GET /RTCM HTTP/1.1\r\nHost: local\r\nNtrip-Version: Ntrip/2.0\r\nauthorization: Basic demo\r\n\r\n");
    assert(handle(c)&&response.find("HTTP/1.1 200 OK")==0&&response.find("gnss/data")!=std::string::npos);
}
