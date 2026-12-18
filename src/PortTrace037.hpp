#pragma once
// Telemetry only. First 24 callbacks per load on this one supported board.
// A writer owns its slot forever. No recycling, blocking or pointer retention.
// Concurrent writers may finish out of order. Only a fully committed prefix
// is published. Consumers must reject a pending or truncated history.
namespace PortTrace037 {
using U=uint64_t;
static constexpr U missing=~U(0);
static constexpr unsigned limit=24;
enum Field:unsigned {
    Header, Time, Client, Provider, Type, Port, PortVendor, PortDevice,
    Switch, UID, Route, Depth, SwitchVendor, SwitchDevice, Upstream,
    Lane, LaneEntry, Host, Controller, Flags, Width
};
enum Flag:unsigned {
    Acquired=1, SameProvider=2, Router=4, LaneSeen=8, Wrapper=16, Root=32, Manager=64
};
enum Kind:unsigned { Start=1, Stop=2 };
struct Row { U value[Width]; };
static_assert(sizeof(Row)==160 && sizeof(Row)*limit<=4096);
struct Journal {
    Row rows[limit];
    unsigned claimed,exhausted,invalid;
    unsigned ready[limit];
    static_assert(__atomic_always_lock_free(sizeof(unsigned),nullptr));
    unsigned count()const{return __atomic_load_n(&claimed,__ATOMIC_ACQUIRE);}
    bool lost()const{return __atomic_load_n(&exhausted,__ATOMIC_ACQUIRE)!=0;}
    bool corrupt()const{return __atomic_load_n(&invalid,__ATOMIC_ACQUIRE)!=0;}
    void mark(){__atomic_store_n(&invalid,1U,__ATOMIC_RELEASE);}
    // Each failed strong exchange requires another successful reservation.
    // No callback ever waits for another callback to commit.
    unsigned reserve(){
        unsigned n=count();
        for(unsigned k=0;k<limit && n<limit;++k){
            if(__atomic_compare_exchange_n(&claimed,&n,n+1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
                return n;
        }
        __atomic_store_n(&exhausted,1U,__ATOMIC_RELEASE);
        return limit;
    }
    void commit(unsigned slot,Kind kind){
        rows[slot].value[Header]=0x03700000U|(slot<<8)|unsigned(kind);
        __atomic_store_n(&ready[slot],1U,__ATOMIC_RELEASE);
    }
    unsigned prefix(unsigned end)const{
        unsigned n=0;
        while(n<end && n<limit && __atomic_load_n(&ready[n],__ATOMIC_ACQUIRE))++n;
        return n;
    }
    // stop() uses only the row number saved on this service, never an object
    // from the provider tree. An invalid token cannot manufacture a teardown.
    bool retire(unsigned token,U now){
        if(!token || token>limit || !__atomic_load_n(&ready[token-1],__ATOMIC_ACQUIRE))return false;
        const U *birth=rows[token-1].value;
        if((birth[Header]&255)!=Start)return false;
        unsigned i=reserve();
        if(i==limit)return false;
        U *v=rows[i].value;
        v[Time]=now;v[Client]=birth[Client];v[Provider]=birth[Provider];
        v[Type]=birth[Type];v[Flags]=token;
        commit(i,Stop);
        return true;
    }
};
// A service has a single-use ticket. If stop races the very first start,
// never publish a later start as though the connection were still alive.
// The report will remain invalid until this kext is unloaded. Do not wait
// here, acquire any locks, or make matching depend on a ticket.
struct Ticket {
    unsigned value=0;
    void publish(Journal &j,unsigned slot){
        unsigned empty=0;
        if(slot>=limit || !__atomic_compare_exchange_n(&value,&empty,slot+1,false,
                   __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))j.mark();
    }
    void close(Journal &j,U now){
        const unsigned previous=__atomic_exchange_n(&value,limit+1,__ATOMIC_ACQ_REL);
        if(!j.retire(previous,now))j.mark();
    }
};
static_assert(sizeof(Journal)<=4096);
static Journal log{};
} // namespace PortTrace037
