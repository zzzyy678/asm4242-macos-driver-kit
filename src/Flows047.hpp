#pragma once
#include "Flow034.hpp"

// An independent view of up to two TX and two RX queues. A slot is not
// a socket. Always use direction + hop + epoch to compare observations.
// Never infer a pairing from equal indexes or order of arrival.
namespace Flow047 {
using namespace Flow034;
struct Snapshot {
    Id version=0x04700001,tick=0,ns=0,selected=0,current=0,overflow=0,paired=0,invalid=0;
    Point tx[2]{},rx[2]{};
    static bool excess(Id bits){
        if(!bits)return false;
        bits&=bits-1;
        return bits&(bits-1);
    }
    void begin(Id mask,Id serial,Id now){
        tick=serial;ns=now;selected=mask;
        current=overflow=paired=invalid=0;
        // Never choose an arbitrary subset when there are extra rings.
        if(excess(mask&txMask))overflow|=mask&txMask;
        if(excess(mask&rxMask))overflow|=mask&rxMask;
        for(unsigned dir=0;dir<2;++dir)for(unsigned i=0;i<2;++i){
            auto &point=dir?rx[i]:tx[i];
            if(point.hop && !(mask&Key{dir*paths+unsigned(point.hop)}.flag()))point={};
        }
    }
    void sample(Key k,const Image &im,const View *v){
        if(!k.valid() || !k.hop() || !(selected&k.flag()) || (overflow&k.flag()) ||
           !tick || !ns || !validImage(k,im,v))return;
        auto *p=k.rx()?rx:tx;
        // Keep the survivor in its slot when its peer leaves. A new
        // generation on an existing hop resets only that Point.
        for(unsigned i=0;i<2;++i)if(p[i].hop==k.hop()){
            p[i].note(k,im,v,tick,ns);return;
        }
        for(unsigned i=0;i<2;++i)if(!p[i].hop){
            p[i].note(k,im,v,tick,ns);return;
        }
    }
    // Under the same short lock used for ASM034Flow publication. A
    // callback may have replaced just one active ring in this tick.
    __attribute__((noinline)) void finish(const Poll029::Access &io,bool accessible){
        current=paired=0;
        for(unsigned dir=0;dir<2;++dir)for(unsigned i=0;i<2;++i){
            auto &p=dir?rx[i]:tx[i];
            if(!p.hop)continue;
            const Key key{dir*paths+unsigned(p.hop)};
            if(!accessible || !io.current(key,uint32_t(p.epoch))){
                p={};continue;
            }
            if(p.tick==tick && !(key.flag()&overflow))current|=key.flag();
        }
        const Id rings=txMask|rxMask;
        invalid=((selected^current)|(selected^io.mask))&rings;
        // An E2E RX option names the local TX ring explicitly. If a
        // direction is incomplete or two RXs claim one TX, leave the
        // associations unresolved. Independent counters remain usable.
        if(invalid)return;
        for(const auto &r:rx){
            if(!r.hop || r.options!=r.asked || (r.options&~Id(0x7f000))!=0x90000000U)continue;
            const unsigned target=(r.options>>12)&127;
            if(!target || target>=paths)continue;
            for(const auto &t:tx)if(t.hop==target && t.options==0x90000000U && t.asked==t.options){
                if(paired&Key{target}.flag()){paired=0;return;}
                paired|=Key{target}.flag()|Key{paths+unsigned(r.hop)}.flag();
            }
        }
    }
};
static_assert(sizeof(Snapshot)==120*8);
}
