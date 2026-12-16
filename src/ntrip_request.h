bool handle(Client& c){
    char *first=strstr(c.request,"\r\n");
    if(!first)return false;
    *first=0;
    char path[38]{},version[12]{},tail;
    if(sscanf(c.request,"GET %37s %11s%c",path,version,&tail)!=2||
        (strcmp(version,"HTTP/1.0")&&strcmp(version,"HTTP/1.1")))return false;
    bool valid=false,v2=false;
    for(char* line=first+2;*line&&*line!='\r';){
        char* end=strstr(line,"\r\n");
        if(!end)return false;
        *end=0;
        if(!strncasecmp(line,"Ntrip-Version: Ntrip/2.0",24))v2=true;
        if(!strncasecmp(line,"Authorization: Basic ",21)){
            uint8_t proof[32];
            valid=!mbedtls_sha256((const uint8_t*)line+21,strlen(line+21),proof,0)
                 &&!mbedtls_ct_memcmp(proof,cfg.proof,32);
        }
        line=end+2;
    }
    if(!strcmp(path,"/")){
        char text[270],response[512];
        int n=snprintf(text,sizeof(text),"STR;%s;RangePair;RTCM 3;;2;;None;;0;0;0;0;RangePair;none;B;N;0;\r\nENDSOURCETABLE\r\n",cfg.mount);
        snprintf(response,sizeof(response),"%s 200 OK\r\nNtrip-Version: Ntrip/2.0\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
            v2?"HTTP/1.1":"SOURCETABLE",v2?"gnss/sourcetable":"text/plain",n,text);
        write(c,response,strlen(response));return false;
    }
    bool matched=path[0]=='/'&&!strcmp(path+1,cfg.mount);
    const char* result=!matched?"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n":
        !valid?"HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"RTCM\"\r\nContent-Length: 0\r\n\r\n":
        v2?"HTTP/1.1 200 OK\r\nNtrip-Version: Ntrip/2.0\r\nContent-Type: gnss/data\r\nConnection: close\r\n\r\n":"ICY 200 OK\r\n";
    return write(c,result,strlen(result))&&valid&&matched;
}
