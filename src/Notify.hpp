#pragma once
#include <stdint.h>

namespace asm_native {
// 25G241 Intel PCI HAL layout as measured on ASM4242 (21 paths).
// Input is a snapshot of clear-on-read status, never a persistent mask.
enum class Event : unsigned { Tx, Rx, RxNE };
struct Notifications {
    static constexpr unsigned paths=21;
    static constexpr unsigned words=(3*paths+31)/32;
    static constexpr unsigned offset=0x37800;
    static_assert(words==2,"ASM4242 notification map");
    static bool valid(unsigned count,unsigned length){
        return count==paths && length==words;
    }
    template<class Handle>
    static unsigned dispatch(const uint32_t (&snapshot)[words],Handle handle){
        unsigned completed=0;
        for(unsigned bit=0;bit<3*paths;++bit){
            if((snapshot[bit/32] & (uint32_t(1)<<(bit%32)))==0)continue;
            handle(static_cast<Event>(bit/paths),bit%paths);
            ++completed;
        }
        return completed;
    }
    // Do not consume status if either manager or the layout is unavailable.
    template<class Read,class Handle>
    static bool service(unsigned count,unsigned length,bool managers,Read read,Handle handle){
        if(!managers || !valid(count,length))return false;
        uint32_t snapshot[words]={};
        for(unsigned w=0;w<words;++w)snapshot[w]=read(offset+4*w);
        // An inaccessible PCI BAR often reads as all ones. At 21 paths the
        // top bit is padding and a fully populated valid snapshot is distinct.
        if(snapshot[1]==UINT32_MAX)return false;
        dispatch(snapshot,handle);
        return true;
    }
};
}
