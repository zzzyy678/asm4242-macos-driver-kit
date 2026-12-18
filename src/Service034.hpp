#pragma once
#include "Access029.hpp"
#include "Flow034.hpp"
#include "Flows047.hpp"
namespace Poll029 {
enum class SampleResult : uint8_t { Invalid, Withdrawn, Ready };
// Only the controller loop runs this service. Hardware images are taken
// under a separate short lock, which is never held across a notification.
// A different queue work loop consumes IP receive completions. Never read
// that queue's software head, commands, descriptors or the queue itself.
struct Asynchronous {
    unsigned seen=0,posts=0,attempts=0;
    Id due=0;
    bool outstanding=false,dispatched=false;
    bool submit(Key k,const Image &s,Id tick){
        const unsigned hw=k.device(s.cp), published=k.posted(s.cp);
        const bool advance=seen!=hw;
        if(advance){
            seen=hw;
            attempts=0;
            dispatched=false;
            outstanding=true;
            due=tick;
        }else if(posts!=published && dispatched){
            // A refill can race a failed manager lookup. Only suppress retries
            // after entering the manager for this cursor in this generation.
            // Neither event proves that a packet reached the network.
            outstanding=false;
        }
        posts=published;
        if(!outstanding || tick<due || attempts>=Poll027::maxAttempts)return false;
        due=tick+(1ULL<<attempts);
        ++attempts;
        return true;
    }
};
struct Counter {
    Id ticks=0, nested=0, images=0, invalid=0,withdrawn=0, stalled=0;
    Id notified[4]={},retired[2]={},ipTxRetired=0,late=0;
    unsigned lastInvalid=0,reason=0;
    uint32_t lastCP[2]={},lastSW[2]={};
    void miss(Key k,unsigned why){++invalid;lastInvalid=k.bit;reason=why;}
};
struct Service {
    // Two control rings and at most twenty IP transmit rings on the main loop.
    Poll027::Track shared[paths+1]{};
    Asynchronous async[paths-1]{};
    uint32_t retryOwner[count]{};
    Counter stats{};
    unsigned position=0;
    bool busy=false;
    Flow034::Snapshot flow{};
    Flow047::Snapshot flows{};
    // Last two producer writes at the onset of a continuous device wait.
    // They can differ from the live producer after background traffic.
    struct WaitStart {
        Id epoch=0,since=0,device=0,posted=0,previous=0,available=0;
    } wait{};
    bool waitCurrent()const{
        const auto &t=flow.tx;
        return t.tick && t.tick==flow.tick && t.epoch==wait.epoch &&
               t.device.since && t.device.since==wait.since;
    }
    Id sampleNS=0;
    void reset(Key k,uint32_t owner){
        retryOwner[k.bit]=owner;
        if(k.bit<=paths)shared[k.bit]={};
        else async[k.bit-paths-1]={};
    }
    void observeTX(Key k,const Image &s,const Poll027::View &v){
        flow.sample(k,s,&v);
        flows.sample(k,s,&v);
        const auto &point=flow.tx;
        if(point.tick==flow.tick && point.waiting && point.device.since==sampleNS && sampleNS)
            wait={point.epoch,sampleNS,k.device(s.cp),k.posted(s.cp),s.ring.previous,s.ring.txWrites};
    }
    // A synchronous completion may have retired work before we publish.
    // Keep the original hardware sample. Only accept a fresh cursor within
    // its completed arc, on the same serialized TX owner and generation.
    template<class Source>
    void confirmTX(Poll027::Binding b,Source &s,Key k,const Image &im,Poll027::View &before){
        Poll027::View after{};
        if(!s.permitted(b) || !s.current(k,im.ring.epoch) || !s.shared(b,k,after))return;
        after.options=im.options;after.size=im.length;after.cp=im.cp;
        if(!after.valid(b,k) || !shared[k.bit].matches(after) ||
           before.prepared!=after.prepared || before.published!=after.published)return;
        const unsigned step=Poll027::View::distance(before.retired,after.retired,before.depth);
        const unsigned done=Poll027::View::distance(before.retired,k.device(im.cp),before.depth);
        if(step && step<=done && s.permitted(b) && s.current(k,im.ring.epoch))
            before.retired=after.retired;
    }
    bool sharedReady(Poll027::Binding b,Key k,const Image &s,Poll027::View &v,bool publishing,bool &defer){
        if(!k.valid() || k.bit>paths || !s.valid(k))return false;
        auto &t=shared[k.bit];
        v.options=s.options;
        v.size=s.length;
        v.cp=s.cp;
        if(v.depth!=s.ring.depth() || v.published!=s.ring.published){
            stats.miss(k,3);return false;
        }
        const unsigned prior=t.retired;
        const bool had=t.ring!=0;
        if(!k.hop()){
            stats.lastCP[k.rx()]=s.cp;
            stats.lastSW[k.rx()]=(v.retired<<16)|v.published;
        }
        auto r=t.inspect(k,v,b,stats.ticks);
        if(k.hop() && r!=Poll027::Result::Invalid && r!=Poll027::Result::Replaced){
            if(r==Poll027::Result::Notify && publishing && !k.rx() &&
               (s.options==0x80000000U || s.options==0x90000000U) && s.ring.options==s.options)
                defer=true;
            else observeTX(k,s,v);
        }
        if(had && prior!=t.retired){
            if(!k.hop())++stats.retired[k.rx()];
            else ++stats.ipTxRetired;
        }
        switch(r){
        case Poll027::Result::Notify:
            if(t.attempts>1)++stats.late;
            return true;
        case Poll027::Result::Stalled:++stats.stalled;break;
        case Poll027::Result::Invalid:stats.miss(k,4);break;
        case Poll027::Result::Replaced:stats.miss(k,5);break;
        default:break;
        }
        return false;
    }
    template<class Source>
    void poll(Poll027::Binding b,Source &s,bool publishing){
        if(busy){++stats.nested;return;}
        if(!b.valid() || !s.permitted(b))return;
        busy=true;
        ++stats.ticks;
        const auto selected=s.selected()&Poll027::channels;
        flow.begin(selected,stats.ticks,sampleNS);
        flows.begin(selected,stats.ticks,sampleNS);
        unsigned calls=0;
        for(unsigned n=0;n<count && calls<Poll027::budget;++n){
            const Key k{position};
            position=(position+1)%count;
            if(!(k.flag()&selected))continue;
            if(!s.permitted(b))break;
            Image im{};
            const auto result=s.sample(b,k,im);
            if(result==SampleResult::Withdrawn){++stats.withdrawn;continue;}
            if(result!=SampleResult::Ready || !im.valid(k) || !im.ring.epoch){
                stats.miss(k,1);continue;
            }
            ++stats.images;
            // A manager may toggle its subscription inside a callback.
            // Keep the per-cursor IP retry budget until the DMA ring itself
            // is replaced. Epoch still guards every sample and dispatch.
            const auto owner=k.hop()?im.ring.lifetime:im.ring.epoch;
            if(owner!=retryOwner[k.bit])reset(k,owner);
            if(!s.permitted(b) || !s.current(k,im.ring.epoch)){
                ++stats.withdrawn;continue;
            }
            bool defer=false;
            Poll027::View v{};
            if(k.rx() && k.hop()){
                flow.sample(k,im,nullptr);
                flows.sample(k,im,nullptr);
                if(!async[k.hop()-1].submit(k,im,stats.ticks))continue;
            }else{
                if(!s.shared(b,k,v)){stats.miss(k,2);continue;}
                if(!sharedReady(b,k,im,v,publishing,defer))continue;
            }
            if(!s.permitted(b) || !s.current(k,im.ring.epoch)){
                if(defer)observeTX(k,im,v);
                ++stats.withdrawn;continue;
            }
            // Re-fetch manager on every dispatch. The normal Apple manager
            // validates the ring and chooses its dedicated soft event source.
            ++calls;
            const bool sent=s.notify(b,k,im.ring.epoch);
            if(defer){
                if(sent)confirmTX(b,s,k,im,v);
                observeTX(k,im,v);
            }
            if(!sent){++stats.withdrawn;continue;}
            ++stats.notified[unsigned(k.rx())+(k.hop()?2:0)];
            // poll() cannot nest. A replacement ring resets this state
            // before its first submit, even if the callback reconfigured it.
            if(k.rx() && k.hop())async[k.hop()-1].dispatched=true;
        }
        busy=false;
    }
};
// The fixed snapshots live in the controller object. Neither is copied
// to the callback stack, and the existing service budget stays unchanged.
static_assert(sizeof(Service)<3072+sizeof(Flow047::Snapshot),"controller-owned state");
}
