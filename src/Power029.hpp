#pragma once
#include "Access029.hpp"

namespace Poll029 {
// Work-loop state. Only the MMIO Access object has a separate lock.
// A single administrative attempt can arm a single initial transition to 3.
// The sleep and shutdown paths are terminal for this diagnostic release.
enum class Phase:uint8_t { Cold, Ready, Waiting, Proof, Enabling, Armed, Entering, Live, Draining, Ended };
enum class Fault:uint8_t {
    None, ColdCheck, Timer, Deadline, Detached, BeforeMap, Map, Busy, Enable, Unprepared,
    BeforeWake, DeadlinePM, Owner, Mask, Wake, Stop, StillRunning, Interrupted
};
enum class Change:uint8_t { Ignore, Start, Down };
struct Power {
    Phase phase=Phase::Cold;
    Fault fault=Fault::None;
    bool pmAttempt=false,initialOff=false,wakeSent=false,entered=false;
    unsigned pmCalls=0,lastState=0,denied=0;
    uint64_t deadline=0;
    void note(Fault f){if(fault==Fault::None)fault=f;}
    bool ready(bool passed){
        if(phase!=Phase::Cold)return false;
        if(!passed){finish(Fault::ColdCheck);return false;}
        phase=Phase::Ready;return true;
    }
    bool wait(){
        if(phase!=Phase::Ready)return false;
        phase=Phase::Waiting;return true;
    }
    bool timer(){
        if(phase!=Phase::Waiting)return false;
        phase=Phase::Proof;return true;
    }
    bool proved(bool woke){
        if(phase!=Phase::Proof || !woke){
            if(phase==Phase::Waiting || phase==Phase::Proof)finish(Fault::Deadline);
            return false;
        }
        phase=Phase::Enabling;return true;
    }
    bool registerPM(){
        if(phase!=Phase::Enabling || pmAttempt){++denied;return false;}
        pmAttempt=true;return true;
    }
    bool allowInitialOff(unsigned long n){
        if(phase!=Phase::Enabling || !pmAttempt || initialOff || n){++denied;return false;}
        initialOff=true;return true;
    }
    bool arm(bool ok,uint64_t due){
        if(phase!=Phase::Enabling)return false;
        if(!ok || !pmAttempt || !initialOff || !due){finish(Fault::Enable);return false;}
        deadline=due;phase=Phase::Armed;return true;
    }
    bool request(){
        if(phase!=Phase::Armed || wakeSent){++denied;return false;}
        wakeSent=true;return true;
    }
    Change state(unsigned long n){
        ++pmCalls;lastState=static_cast<unsigned>(n);
        if(n==3){
            if(phase==Phase::Armed && wakeSent)return Change::Start;
            if(phase!=Phase::Live && phase!=Phase::Entering)++denied;
        }else if(n<3){
            if(phase==Phase::Entering || phase==Phase::Live){
                drain(Fault::None);return Change::Down;
            }
        }else ++denied;
        return Change::Ignore;
    }
    bool enter(bool ok,uint64_t now){
        if(phase!=Phase::Armed || !wakeSent)return false;
        if(!ok || now>=deadline){finish(ok?Fault::DeadlinePM:Fault::BeforeWake);return false;}
        phase=Phase::Entering;return true;
    }
    bool start(){
        if(phase!=Phase::Entering || entered){++denied;return false;}
        entered=true;phase=Phase::Live;return true;
    }
    bool forward()const{return phase==Phase::Live && entered;}
    bool polling()const{return phase==Phase::Armed || phase==Phase::Entering || forward();}
    void drain(Fault why){
        note(why);
        if(phase!=Phase::Ended)phase=Phase::Draining;
    }
    void finish(Fault why){
        note(why);
        phase=Phase::Ended;
    }
};
struct Mapping {
    uint64_t address,physical,length;
    uint32_t bar,upper;
    bool valid()const{
        // Only memory, non-prefetchable. A 64-bit BAR below 4 GiB
        // still has the type flag and must match both halves.
        const auto type=bar&15;
        const uint64_t base=(bar&~15U)|(uint64_t(upper)<<32);
        return (type==0 || type==4) && !upper && address && !(address&0xfff) &&
            length==0x40000 && address<=~uint64_t(0)-length &&
            physical==base && base && !(base&0x3ffff);
    }
};
}
