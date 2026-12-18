#pragma once
#include "Notify.hpp"

namespace asm_native {
// Private fields confirmed against x86_64 25G241 only. Read a bounded
// snapshot; never write object storage or call the Intel NHI subclass.
struct IRQ25 {
    static constexpr unsigned nhiSize=0xe8, halSize=0x1c8, managerSize=0x38;
    template<class T, unsigned Offset, unsigned Size>
    static T field(const void *base){
        static_assert(Offset+sizeof(T)<=Size && Offset%alignof(T)==0,"invalid member");
        T result{};
        __builtin_memcpy(&result,static_cast<const unsigned char *>(base)+Offset,sizeof(T));
        return result;
    }
    template<class Callback>
    static bool matches(const void *hal,unsigned size,const void *nhi,
                        const void *target,Callback action){
        static_assert(sizeof(Callback)==8 && sizeof(void *)==8,"x86_64 only");
        return hal && size==halSize && nhi && target && action &&
            field<const void *,0xb8,halSize>(hal)==nhi &&
            field<Callback,0xd0,halSize>(hal)==action &&
            field<const void *,0xd8,halSize>(hal)==target;
    }
    struct Managers { void *tx; void *rx; };
    static Managers snapshot(const void *nhi,unsigned size,const void *hal){
        if(!nhi || size!=nhiSize || !hal ||
           field<const void *,0x98,nhiSize>(nhi)!=hal ||
           !(field<uint8_t,0xc0,nhiSize>(nhi)&1) ||
           !Notifications::valid(field<uint32_t,0xcc,nhiSize>(nhi),
                                 field<uint32_t,0xd0,nhiSize>(nhi)))return {};
        return {field<void *,0xb0,nhiSize>(nhi),field<void *,0xb8,nhiSize>(nhi)};
    }
};

// Called only on the HAL's serialized work loop. The loop is recursive:
// reject nested notifications before touching clear-on-read status.
struct IRQSession {
    enum class State { Standby, Bound, Dispatching, Stopped };
    State state=State::Standby;
    uint64_t callbacks=0,skipped=0,invalid=0,events[3]={},control[2]={};
    bool bind(bool original,bool poweredOff){
        if(!original || !poweredOff || state!=State::Standby)return false;
        state=State::Bound;
        return true;
    }
    void stop(){state=State::Stopped;}
    template<class Source>
    void interrupt(Source &src){
        ++callbacks;
        if(state!=State::Bound){++skipped;return;}
        state=State::Dispatching;
        auto m=src.managers();
        if(!m.tx || !m.rx || m.tx==m.rx || !src.valid(m) || state!=State::Dispatching){
            ++skipped;
        }else{
            const bool ok=Notifications::service(Notifications::paths,Notifications::words,true,
                [&](unsigned address){return src.read(address);},
                [&](Event event,unsigned index){
                    if(state!=State::Dispatching)return;
                    unsigned i=static_cast<unsigned>(event);
                    ++events[i];
                    if(index==0 && i<2)++control[i];
                    src.deliver(m,event,index);
                });
            if(!ok)++invalid;
        }
        if(state==State::Dispatching)state=State::Bound;
    }
};
}
