#pragma once
#include "Power029.hpp"
namespace PM035 {
enum class Publication { Ready, Wait, Changed, Expired };
// IOService.h: a parent's getPowerState() can still be the old ordinal
// during its child's setPowerState(). The desired value is available from
// the start of the transition. Only the first synchronous PM3 preflight
// may observe that lag. Neither getter alone authorizes a config write.
struct Transition {
    // PCI earlyWake may execute on a different thread. Only exchange a
    // sequence number there. No new waits, queues, PCI or register access.
    uint32_t wakeSerial=0;
    uint32_t before=0,observed=0,calls=0;
    bool requested=false,zero=false,scope=false,wrong=false,delayed=false;
    mutable bool currentOn=false;
    // Only the gated PM3 call owns this interval. poweredStart is nested
    // inside it, before the NHI finishes creating its ring managers.
    bool inside=false,pending=false,timerLost=false;
    uint32_t deferred=0,waits=0;
    uint64_t firstDeferred=0,returned=0;
    static constexpr uint32_t maxWaits=64;
    static constexpr uint64_t maxDelay=100000000ULL;
    void defer(uint64_t now){
        if(!deferred)firstDeferred=now;
        if(deferred!=~0U)++deferred;
    }
    void endCall(const Poll029::Power &s,uint64_t now){
        inside=false;
        returned=now;
        pending=s.forward();
    }
    // A wait is never authority to access config space, MMIO or a ring.
    // A Ready result still requires the complete normal PCI and BAR checks.
    Publication publication(const Poll029::Power &s,unsigned current,unsigned desired,uint64_t now){
        if(!pending || inside || scope || wrong || timerLost || !requested || !calls ||
           !s.forward() || s.lastState!=3 || s.denied || s.fault!=Poll029::Fault::None ||
           desired!=2 || observed!=serial() || !returned || now<returned)return Publication::Changed;
        if(now>=s.deadline || now-returned>=maxDelay)return Publication::Expired;
        if(current==2){currentOn=true;return Publication::Ready;}
        if(current!=0 || currentOn || !delayed || !zero || s.pmCalls!=calls || calls!=2 ||
           before==~0U || observed!=before+1)return Publication::Changed;
        if(waits>=maxWaits)return Publication::Expired;
        ++waits;
        return Publication::Wait;
    }
    uint32_t serial() const{return __atomic_load_n(&wakeSerial,__ATOMIC_ACQUIRE);}
    void completed(){__atomic_add_fetch(&wakeSerial,1U,__ATOMIC_RELEASE);}
    void arm(){
        before=serial();
        requested=true;
    }
    void note(const Poll029::Power &s,bool receiver){
        if(scope || ((inside || pending) && !receiver))wrong=true;
        if(!requested || s.phase!=Poll029::Phase::Armed || !s.wakeSent)return;
        if(!receiver)wrong=true;
        if(s.lastState==0 && s.pmCalls==1 && receiver)zero=true;
    }
    bool open(const Poll029::Power &s,unsigned current,unsigned desired){
        if(!requested || scope || wrong || calls || !s.wakeSent || s.lastState!=3 ||
           s.phase!=Poll029::Phase::Armed || s.entered || !s.initialOff || !s.pmAttempt ||
           s.fault!=Poll029::Fault::None || s.denied || desired!=2 || !s.pmCalls)return false;
        calls=s.pmCalls;
        observed=serial();
        if(current==0){
            if(!zero || calls!=2 || before==~0U || observed!=before+1)return false;
            delayed=true;
        }else if(current!=2)return false;
        scope=true;
        return true;
    }
    bool valid(const Poll029::Power &s,unsigned current,unsigned desired)const{
        if(!scope)return current==2;
        if(current==2)currentOn=true;
        return !wrong && s.pmCalls==calls && s.lastState==3 && !s.denied && !s.entered &&
               s.phase==Poll029::Phase::Armed && desired==2 && observed==serial() &&
               (current==2 || (current==0 && !currentOn && delayed && calls==2 && zero));
    }
    void close(){scope=false;}
};
}
