#pragma once
#include <stdint.h>
namespace asm_native {
// Bound to the measured X870-I PCI chain. This describes only a candidate
// host, not compatibility with Apple power transitions or DMA.
struct Board {
    uint32_t id, classCode, downstream, upstream;
    unsigned device, function, bridgeDevice, bridgeFunction;
    bool busy,tunnel,overridePresent;
    bool eligible()const{
        return id==0x24251b21U && classCode==0x0c0340 &&
            downstream==0x24231b21U && upstream==0x24211b21U &&
            device==0 && function==0 && bridgeDevice==3 && bridgeFunction==0 &&
            !busy && !tunnel && !overridePresent;
    }
};
template<class Mail,class Idle>
bool handshake(Mail mailbox, Idle idle){
    uint32_t reply=0;
    if(!idle() || !mailbox(0x0180U,reply) || reply!=0x000f0100U || !idle())return false;
    reply=0;
    return mailbox(0x0102U,reply) && reply==0x100U && idle();
}
}
