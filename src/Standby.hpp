#pragma once
#include "IRQ25.hpp"
namespace asm_native {
// Only compare pointers in retained provider objects. Never follow a private
// pointer, invoke the callback, or access PCI MMIO here.
struct Standby {
    enum Flag : unsigned {Parent=1,Owner=2,Target=4,Action=8,Loop=16,Off=32,
                          Cold=64,NoManagers=128,Layout=256,Source=512};
    static constexpr unsigned core=Parent|Owner|Target|Action|Loop|Off|Cold|NoManagers;
    template<class Fn>
    static unsigned observe(const void *n,unsigned ns,const void *h,unsigned hs,
                            const void *loop,Fn original){
        if(!n || !h || ns!=IRQ25::nhiSize || hs!=IRQ25::halSize)return 0;
        constexpr unsigned N=IRQ25::nhiSize,H=IRQ25::halSize;
        unsigned f=0;
        if(IRQ25::field<const void *,0x98,N>(n)==h)f|=Parent;
        if(IRQ25::field<const void *,0xb8,H>(h)==n)f|=Owner;
        if(IRQ25::field<const void *,0xd8,H>(h)==n)f|=Target;
        if(original && IRQ25::field<Fn,0xd0,H>(h)==original)f|=Action;
        if(loop && IRQ25::field<const void *,0xa0,H>(h)==loop)f|=Loop;
        if(!IRQ25::field<uint64_t,0xf0,H>(h))f|=Off;
        if(!(IRQ25::field<uint8_t,0xc0,N>(n)&1))f|=Cold;
        if(!IRQ25::field<void *,0xb0,N>(n) && !IRQ25::field<void *,0xb8,N>(n))f|=NoManagers;
        if(IRQ25::field<uint32_t,0x14c,H>(h)==0x38200 &&
           IRQ25::field<uint32_t,0x150,H>(h)==Notifications::offset)f|=Layout;
        if(IRQ25::field<void *,0x1a0,H>(h))f|=Source;
        return f;
    }
};
}
