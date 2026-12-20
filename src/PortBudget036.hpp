#pragma once
// Read the board profile's logical PCI allocations in IORegistry.
// An offline tunnel may have closed hardware apertures.
namespace Budget036 {
using U=uint64_t;
using Word=uint32_t;
constexpr U MiB=1ULL<<20;
struct Range {
    Word type,hi,lo,parent,ph,pl,sh,sl;
    constexpr Range():Range(0,0,0){}
    constexpr Range(Word kind,U base,U size):
        type(kind),hi(base>>32),lo(Word(base)),parent(kind),ph(hi),pl(lo),sh(size>>32),sl(Word(size)){}
    constexpr U start()const{return U(hi)<<32|lo;}
    constexpr U bytes()const{return U(sh)<<32|sl;}
    constexpr U end()const{return start()+bytes();}
    constexpr bool admits(const Range &x)const{
        return type==x.type && (!x.bytes() || (x.start()>=start() && x.end()<=end()));
    }
    constexpr bool intersects(const Range &x)const{
        return bytes() && x.bytes() && start()<x.end() && x.start()<end();
    }
};
static_assert(sizeof(Range)==32);
struct Bridge {
    const char *bdf;
    Word pci;
    unsigned dev,fn,hp,first,last;
    Range ranges[3];
    constexpr bool admits(const Bridge &b)const{
        return first<b.first && b.last<=last && b.last>=b.first && ranges[0].admits(b.ranges[0]) &&
                ranges[1].admits(b.ranges[1]) && ranges[2].admits(b.ranges[2]);
    }
    constexpr bool conflicts(const Bridge &b)const{
        return !(last<b.first || b.last<first) || ranges[0].intersects(b.ranges[0]) ||
            ranges[1].intersects(b.ranges[1]) || ranges[2].intersects(b.ranges[2]);
    }
};
}

namespace Scope038 {
struct Capability053 final {
    uint32_t express, device, link, slot;
    constexpr bool reports() const {
        return ((express & 0xf0)==0x40 || (express & 0xf0)==0x60) &&
            (link & 0x100000) && (!(express & 0x100) || (slot & 0x40));
    }
};
}

#include "Board049.hpp"

namespace Budget036 {
// Preserve the receipt layout. The upstream bridge always occupies slot 3.
// A shorter reviewed path has exactly two unused slots per absent ancestor.
static_assert(firstBridge<=3 && sizeof(path)/sizeof(*path)==8);
constexpr bool used(unsigned i){
    return i<18 && (i<8?i>=firstBridge:i>=8+firstBridge);
}
constexpr bool consistent(){
    if(path[firstBridge].ranges[0].end()>lowLimit || path[firstBridge].ranges[1].end()>highLimit)return false;
    for(unsigned i=firstBridge+1;i<8;++i)if(!path[i<4?i-1:3].admits(path[i]))return false;
    for(unsigned i=4;i<8;++i){
        const auto &p=path[i];
        if(i<6 && (p.last-p.first<2 || p.ranges[0].bytes()<MiB))return false;
        for(unsigned j=4;j<i;++j)if(p.conflicts(path[j]))return false;
    }
    return true;
}
static_assert(consistent() && sizeof(path[0].ranges)==96);
struct Identity {
    U id[18];
    bool bind(unsigned i,U x){
        if(!x || !used(i) || id[i])return false;
        for(auto v:id)if(x==v)return false;
        id[i]=x;
        return true;
    }
    bool complete()const{
        for(unsigned i=0;i<18;++i)if(used(i)!=bool(id[i]))return false;
        return true;
    }
    bool same(const Identity &other)const{
        for(unsigned i=0;i<18;++i)if(used(i)!=bool(id[i]) || id[i]!=other.id[i])return false;
        return true;
    }
};
enum class Why:unsigned {
    OK, Missing, Busy, Power, IdentityChanged, Hardware, Address, Mode, Ranges, Trigger,
    Child, Internal, Generation, Link, Incomplete, Unchecked
};
} // namespace Budget036
