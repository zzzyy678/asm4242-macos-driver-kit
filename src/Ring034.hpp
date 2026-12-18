#pragma once
#include "Service034.hpp"
#include "IRQ25.hpp"

namespace Poll029 {
// For a retained Apple NHI and the manager's immutable array only while
// holding the controller gate. The host checks each object type and size
// before handing it down. No command, table, DMA or queue dereferences.
struct Ring {
    using Q=asm_native::IRQ25;
    static constexpr unsigned txSize=0xd0,rxSize=0xe8;
    const void *nhi,*hal,*loop;
    template<unsigned O,class T=const void *>
    static T managerField(const void *p){return Q::field<T,O,Q::managerSize>(p);}
    const void *array(const void *manager)const{
        if(!manager || !nhi || !hal || !loop || managerField<0x10>(manager)!=nhi ||
           managerField<0x18>(manager)!=hal || managerField<0x20,uint32_t>(manager)!=paths)return nullptr;
        return managerField<0x28>(manager);
    }
    template<bool Rx,unsigned O,class T=const void *>
    static T field(const void *p){return Q::field<T,O,(Rx?rxSize:txSize)>(p);}
    bool member(Key k,const void *r)const{
        // These offsets are shared by both directions and fixed at init.
        return k.valid() && r && nhi && hal && loop && field<false,0x18>(r)==nhi &&
               field<false,0x20>(r)==hal && field<false,0x2c,unsigned>(r)==k.hop() &&
               field<false,0x30,unsigned>(r)==k.desc() && field<false,0x34,unsigned>(r)==k.option();
    }
    template<bool Rx>
    bool view(Poll027::Binding b,Key k,const void *manager,const void *r,Poll027::View &out)const{
        if(!b.valid() || b.owner!=reinterpret_cast<Id>(nhi) || k.rx()!=Rx ||
           (Rx && k.hop()) || !member(k,r) || !array(manager))return false;
        if(field<Rx,(Rx?0xc0:0xb8)>(r)!=loop || field<Rx,(Rx?0xc8:0xc0)>(r) ||
           field<Rx,(Rx?0xe0:0xcc),uint8_t>(r) || field<Rx,0x28,uint8_t>(r)!=1 ||
           field<Rx,0x29,uint8_t>(r)!=1 || field<Rx,(Rx?0xb9:0xb5),uint8_t>(r) ||
           !field<Rx,0x78>(r))return false;
        const auto q=field<Rx,0x10,Id>(r),buf=field<Rx,0x70,Id>(r);
        if(!q || !buf)return false;
        out={b,reinterpret_cast<Id>(manager),reinterpret_cast<Id>(r),q,buf,k.bit,
            field<Rx,0x38,unsigned>(r),field<Rx,0x48,unsigned>(r),field<Rx,0x50,unsigned>(r),
            field<Rx,0x4c,unsigned>(r),0,0,0,true,true,true,false,false};
        return true;
    }
};
}
