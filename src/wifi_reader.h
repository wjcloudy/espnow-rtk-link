// Included in fleet. Only this worker reads the socket. Parsing,
// authentication, replay windows and link transitions stay on the loop.
namespace reader {
constexpr unsigned depth=256;
struct Item { sockaddr_in src; int len; Wire wire; };
StaticQueue_t control;
QueueHandle_t queue=nullptr;
std::atomic<bool> active{false},closing{false};
std::atomic<unsigned> overflow{0},errors{0},peak{0},received{0};
unsigned auth=0,stale=0,invalid=0,failed=0,sendErrors=0;
void worker(void*){
    Item item{};
    while(!closing){
        socklen_t size=sizeof(item.src);
        item.len=recvfrom(radioFd,&item.wire,sizeof(Wire),0,(sockaddr*)&item.src,&size);
        if(item.len<0){
            if(errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=ETIMEDOUT){
                errors++;vTaskDelay(1);
            }
            continue;
        }
        received++;
        if(!xQueueSend(queue,&item,0)){overflow++;continue;}
        unsigned used=uxQueueMessagesWaiting(queue);
        unsigned old=peak.load();
        while(used>old&&!peak.compare_exchange_weak(old,used)){}
    }
    active=false;
    vTaskDelete(nullptr);
}
bool start(){
    if(active)return false;
    if(!queue){
        auto data=static_cast<uint8_t*>(ps_malloc(depth*sizeof(Item)));
        if(!data)return false;
        queue=xQueueCreateStatic(depth,sizeof(Item),data,&control);
        if(!queue){free(data);return false;}
    }
    // Bounded wait lets the old reader retire before closing or reusing its fd.
    timeval timeout{0,40000};
    if(setsockopt(radioFd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)))return false;
    xQueueReset(queue);peak=0;closing=false;active=true;
    if(xTaskCreatePinnedToCore(worker,"rp-udp",4096,nullptr,4,nullptr,0)!=pdPASS){
        active=false;return false;
    }
    return true;
}
void stop(){
    closing=true;
    while(active)vTaskDelay(1);
}
TransferDiag before{};
void beginRun(){
    peak=uxQueueMessagesWaiting(queue);
    before={0,overflow.load(),auth,stale,invalid,errors.load(),0};
}
TransferDiag report(uint32_t failedTx){
    return {failedTx,overflow.load()-before.overflow,auth-before.auth,stale-before.stale,
        invalid-before.invalid,errors.load()-before.errors,peak.load()};
}
void print(){
    logfUSB("LINKSTATS active=%u depth=%u capacity=%u peak=%u received=%u overflow=%u auth=%u stale=%u invalid=%u rx_errors=%u tx_failed=%u socket_send_errors=%u\n",
        unsigned(active.load()),queue?unsigned(uxQueueMessagesWaiting(queue)):0u,depth,
        peak.load(),received.load(),overflow.load(),auth,stale,invalid,errors.load(),failed,sendErrors);
}
}
