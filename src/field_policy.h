#pragma once
// Rover actions are also reachable through USB and from the other board.
namespace fieldPolicy {
constexpr bool allowedInTunnel(int op){
    return op==1||op==4||op==5||op==6||op==11||op==12||op==13;
}
constexpr bool remoteBusy(int op,bool waiting,bool running){
    return waiting||(running&&op!=8);
}
constexpr bool allowRoute(bool enable,bool recording){
    return !enable||!recording;
}
}
