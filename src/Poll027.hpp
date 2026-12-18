#pragma once
#include <stdint.h>
#if defined(ASM_NATIVE_PM) || defined(ASM_NATIVE_IRQ)
#error "Do not combine the polling experiment with previous activation paths"
#endif

// All decisions run on one serialized work loop. No timer, PCI, DMA, OS
// objects or interrupt source in this layer. The caller supplies snapshots,
// not pointers into a live ring. The Apple ring remains the only consumer.
namespace Poll027 {
using Id = uint64_t;
constexpr unsigned paths=21, count=2*paths;
constexpr uint32_t maskBase=0x38200, statusBase=0x37800;
constexpr uint64_t channels=(uint64_t(1)<<count)-1;
constexpr uint64_t control=1ULL | (1ULL<<paths);
constexpr uint32_t enabled=1U<<31;
constexpr unsigned maxDepth=4096;   // Local admission ceiling, not a HW maximum.
constexpr unsigned budget=8, maxAttempts=4;
struct Key {
    unsigned bit;
    bool valid()const{return bit<count;}
    bool rx()const{return bit>=paths;}
    unsigned hop()const{return bit%paths;}
    uint64_t flag()const{return valid()?1ULL<<bit:0;}
    uint32_t desc()const{return (rx()?0x8000U:0)+16*hop();}
    uint32_t option()const{return (rx()?0x29800U:0x19800U)+32*hop();}
    unsigned device(uint32_t cp)const{return rx()?cp>>16:cp&0xffff;}
    unsigned posted(uint32_t cp)const{return rx()?cp&0xffff:cp>>16;}
};
struct Binding {
    Id owner, generation;
    bool valid()const{return owner && generation;}
    bool same(Binding x)const{return owner==x.owner && generation==x.generation;}
};
// Returned by a pinned same-work-loop source. No sampling an unrelated
// dedicated loop. Read the Apple retirement cursor, never change it.
struct View {
    Binding binding;
    Id manager, ring, queue, buffer;
    unsigned bit, depth, prepared, published, retired;
    uint32_t options, size, cp;
    bool active, serialized, stable, dedicated, manual;
    static unsigned distance(unsigned from,unsigned to,unsigned n){
        return to>=from?to-from:n-from+to;
    }
    bool valid(Binding b,Key k)const{
        if(!k.valid() || bit!=k.bit || !binding.same(b) || !b.valid() ||
           !manager || !ring || !queue || !buffer || !active || !serialized ||
           !stable || dedicated || manual || !(options&enabled) || options==~0U ||
           depth<2 || depth>maxDepth || (size&0xffff)!=depth ||
           (size&(k.rx()?0xf0000000U:0xffff0000U)) ||
           (!k.hop() && depth!=(k.rx()?17U:10U)))return false;
        const unsigned hw=k.device(cp);
        if(hw>=depth || prepared>=depth || published>=depth || retired>=depth ||
           k.posted(cp)!=published)return false;
        const unsigned posted=distance(retired,published,depth);
        return distance(retired,hw,depth)<=posted && posted<=distance(retired,prepared,depth);
    }
};
enum class Result : unsigned {
    Inactive, Invalid, Replaced, Busy, Empty, Backoff, Stalled, Notify
};
struct Track {
    Id manager=0, ring=0, queue=0, buffer=0, due=0;
    unsigned depth=0, retired=0, attempts=0;
    bool matches(const View &v)const{
        return manager==v.manager && ring==v.ring && queue==v.queue &&
               buffer==v.buffer && depth==v.depth;
    }
    Result inspect(Key k,const View &v,Binding owner,Id tick){
        if(!v.valid(owner,k))return Result::Invalid;
        if(!ring){
            manager=v.manager; ring=v.ring; queue=v.queue; buffer=v.buffer;
            depth=v.depth; retired=v.retired;
        }
        if(!matches(v))return Result::Replaced;
        if(retired!=v.retired){
            retired=v.retired;
            attempts=0;
            due=0;
        }
        if(k.device(v.cp)==v.retired)return Result::Empty;
        if(attempts>=maxAttempts)return Result::Stalled;
        if(tick<due)return Result::Backoff;
        // A notification is just a request. The only acknowledgement is a
        // new software retirement cursor or a new ring lifetime. Additional
        // device progress alone never resets an exhausted attempt budget.
        due=tick+(1ULL<<attempts);
        ++attempts;
        return Result::Notify;
    }
};
struct Stats {
    Id ticks=0, sampled=0, skipped=0, invalid=0, replaced=0, notified=0,
       stalled=0, backoffs=0, retiredBatches=0, nested=0, stops=0;
};
struct Engine {
    Binding binding{};
    uint64_t wanted=0;
    uint64_t admitted=0;
    Id revision=0;
    bool inside=false, closed=false;
    unsigned position=0;
    Stats stats{};
    Track track[count]{};
    bool begin(Binding b,uint64_t allow=control){
        if(closed || inside || binding.valid() || !b.valid() || !allow ||
           (allow&~channels))return false;
        binding=b; admitted=allow;
        ++revision;
        return true;
    }
    void end(){
        // Terminal. The caller must tear down timer, gate and retained owner
        // before constructing another engine. Never reuse an old callback.
        if(!closed){++revision; ++stats.stops;}
        closed=true; wanted=0; admitted=0;
    }
    uint32_t mask(unsigned word)const{
        return word<2?uint32_t(wanted>>(32*word)):0;
    }
    bool request(Binding b,unsigned word,uint32_t value){
        if(closed || !binding.valid() || !binding.same(b) || word>=2)return false;
        uint64_t next=(wanted&~(0xffffffffULL<<(32*word)))|(uint64_t(value)<<(32*word));
        if(next&~admitted)return false;
        uint64_t changed=next^wanted;
        if(changed){
            ++revision;
            for(unsigned i=0;i<count;++i)if(changed&(1ULL<<i))track[i]={};
            wanted=next;
        }
        return true;
    }
    bool current(Binding b,Id rev)const{
        return !closed && binding.valid() && b.same(binding) && revision==rev;
    }
    // Monotonic logical ticks, one per timer firing. No spinning, sleeping,
    // immediate rearming or unbounded work when a callback cannot retire.
    template<class Source>
    void poll(Binding b,Source &s){
        if(inside){++stats.nested;return;}
        if(!current(b,revision) || !wanted){++stats.skipped;return;}
        inside=true;
        const Id rev=revision;
        if(!s.permitted(b) || !current(b,rev)){++stats.skipped;inside=false;return;}
        ++stats.ticks;
        unsigned calls=0;
        for(unsigned n=0;n<count && calls<budget;++n){
            Key k{position};
            position=(position+1)%count;
            if(!current(b,rev))break;
            if(!(wanted&k.flag()))continue;
            View v{};
            if(!s.permitted(b) || !current(b,rev))break;
            if(!s.sample(b,k,v)){++stats.invalid;continue;}
            if(!current(b,rev) || !s.permitted(b) || !current(b,rev))break;
            ++stats.sampled;
            Track &t=track[k.bit];
            const unsigned prior=t.retired;
            const bool known=t.ring!=0;
            const Result r=t.inspect(k,v,b,stats.ticks);
            if(known && t.retired!=prior)++stats.retiredBatches;
            switch(r){
            case Result::Invalid:++stats.invalid;break;
            case Result::Replaced:++stats.replaced;break;
            case Result::Backoff:++stats.backoffs;break;
            case Result::Stalled:++stats.stalled;break;
            case Result::Notify:
                ++stats.notified; ++calls;
                // May re-enter, disable, destroy or replace a ring. No use of
                // a saved Apple object after delivery. Check epoch next time.
                s.notify(b,k,v);
                break;
            default:break;
            }
        }
        inside=false;
    }
};
static_assert(sizeof(Engine)<=3072,"Allocate in HAL-owned state, never on callback stack");
}
