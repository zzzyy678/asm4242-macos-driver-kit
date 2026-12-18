#pragma once
#include <stdint.h>

namespace asm_native {
// No timeout retry: even a failed HAL call may have installed PM callbacks.
struct Activation {
    uint32_t claimed=0;
    bool claim(bool admin,bool command,bool ready){
        if(!admin || !command || !ready)return false;
        uint32_t idle=0;
        return __atomic_compare_exchange_n(&claimed,&idle,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
};
struct EmptyTunnels {
    unsigned mask=0;
    bool accept(unsigned port,uint32_t id,uint16_t status,bool empty){
        if(port>1 || id!=0x24231b21U || status==0 || (status&0x2800U) || !empty ||
           (mask&(1U<<port)))return false;
        mask|=1U<<port;
        return true;
    }
    bool acceptAttached(unsigned port,uint32_t id,uint16_t status,uint16_t slot,bool online,bool witnessed){
        if(port>1 || id!=0x24231b21U || !(status&0x2000U) || !(status&0x000fU) ||
           !(slot&0x0040U) || !online || !witnessed || (mask&(1U<<port)))return false;
        mask|=1U<<port;
        return true;
    }
    bool ready()const{return mask==3;}
};
}
