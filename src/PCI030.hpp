#pragma once
#include "Power029.hpp"

// This board boots with both decode and bus mastering off. Bind a single
// attempt to this exact provider and map. Transition only while the Apple
// work loop is gated, never with the register lock held. Do not clear status.
namespace PCI030 {
constexpr uint16_t off=0, memory=0x402, master=0x406;
constexpr uint32_t aperture=0x40000;
enum class Step:uint8_t { Cold, Memory, Master, Returned, Uncertain };
enum class Issue:uint8_t { None, Order, Reentered, Changed, Refused, Unconfirmed,
                           NotIdle, NotReady, InUse, Expired };
struct Picture {
    Poll029::Config cfg{};
    Poll029::Mapping map{};
    uint64_t owner=0;
    uint16_t status=0,express=0;
    bool sameOwner=false;
    bool coldInfo()const{
        return sameOwner && owner && cfg.pci==0x24251b21 && cfg.classCode==0x0c0340 &&
            cfg.pm==1 && cfg.status==0 && cfg.msi==0x00866805 && cfg.msix==0x000f7811 &&
            status==0x10 && !(express&0x20) && (map.bar&15)==4 && !map.upper &&
            (map.bar&~15U) && !(map.bar&(aperture-16));
    }
    bool cold()const{return cfg.command==off && coldInfo();}
    bool valid(uint16_t want)const{
        return coldInfo() && cfg.command==want && map.valid() &&
               (want==off || want==memory || (want==master && cfg.valid()));
    }
    bool same(const Picture &b)const{
        return owner==b.owner && map.address==b.map.address && map.physical==b.map.physical &&
               map.length==b.map.length && map.bar==b.map.bar && map.upper==b.map.upper;
    }
};
struct Ledger {
    uint16_t before[4]{},asked[4]{},after[4]{};
    unsigned writes=0,verified=0,scans=0;
    uint16_t command=0,status=0,express=0;
    Step step=Step::Cold;
    Issue first=Issue::None,last=Issue::None;
    bool busy=false,interrupted=false,returnStarted=false;
    bool holds()const{return step==Step::Memory || step==Step::Master || step==Step::Uncertain;}
    bool problem(Issue reason){
        if(first==Issue::None)first=reason;
        last=reason;
        return false;
    }
    uint64_t log(const uint16_t (&v)[4])const{
        return v[0] | (uint64_t(v[1])<<16) | (uint64_t(v[2])<<32) | (uint64_t(v[3])<<48);
    }
};
struct Lease : Ledger {
    Picture entry{};
    bool live()const{return step==Step::Master && !busy && !interrupted && first==Issue::None;}
    bool lost(){
        if(holds())step=Step::Uncertain;
        return problem(Issue::Changed);
    }
private:
    struct Guard {
        Lease &l;
        explicit Guard(Lease &v):l(v){l.busy=true;}
        ~Guard(){l.busy=false;}
    };
    bool overlap(){
        if(!busy)return false;
        interrupted=true;problem(Issue::Reentered);return true;
    }
    template<class Host> Picture snap(Host &h){
        auto p=h.picture();
        command=p.cfg.command;status=p.status;express=p.express;
        return p;
    }
    template<class Host> bool confirm(Host &h,uint16_t value){
        const auto p=snap(h);
        if(!entry.same(p) || !p.valid(value))return lost();
        return true;
    }
    template<class Host> bool idle(Host &h,uint16_t value){
        if(!confirm(h,value))return false;
        ++scans;
        if(!h.stopped())return problem(Issue::NotIdle);
        return confirm(h,value);
    }
    template<class Host> bool write(Host &h,uint16_t from,uint16_t to,Step next){
        if(writes>=4 || !busy || !((from==off && to==memory && step==Step::Cold) ||
            (from==memory && to==master && step==Step::Memory) ||
            (from==master && to==memory && step==Step::Master) ||
            (from==memory && to==off && step==Step::Memory)))return problem(Issue::Order);
        if(!confirm(h,from))return false;
        if(interrupted)return problem(Issue::Reentered);
        const unsigned j=writes++;
        before[j]=from;asked[j]=to;after[j]=0xffff;
        h.command(to);
        const auto p=snap(h);
        after[j]=p.cfg.command;
        if(!entry.same(p) || !p.valid(to)){
            if(entry.same(p) && p.valid(from))return problem(Issue::Refused);
            step=Step::Uncertain;return problem(Issue::Unconfirmed);
        }
        ++verified;step=next;
        return !interrupted || problem(Issue::Reentered);
    }
public:
    template<class Host> bool decode(Host &h){
        if(overlap())return false;
        Guard g(*this);
        if(step!=Step::Cold || writes || first!=Issue::None)return problem(Issue::Order);
        if(!h.readyFor(memory))return problem(Issue::NotReady);
        entry=snap(h);
        return (entry.valid(off) || problem(Issue::Changed)) &&
               write(h,off,memory,Step::Memory) && idle(h,memory) && !interrupted;
    }
    template<class Host> bool dma(Host &h){
        if(overlap())return false;
        Guard g(*this);
        if(step!=Step::Memory || writes!=1 || verified!=1 || first!=Issue::None)
            return problem(Issue::Order);
        if(!h.readyFor(master))return problem(Issue::NotReady);
        if(!idle(h,memory))return false;
        if(!h.readyFor(master))return problem(Issue::Expired);
        return write(h,memory,master,Step::Master) && idle(h,master) && !interrupted;
    }
    template<class Host> bool check(Host &h,uint16_t want){
        if(overlap())return false;
        Guard g(*this);
        if((want!=memory || step!=Step::Memory) && (want!=master || step!=Step::Master))
            return problem(Issue::Order);
        return !interrupted && confirm(h,want) && !interrupted;
    }
    template<class Host> bool giveBack(Host &h,bool softwareStopped){
        if(overlap())return false;
        Guard g(*this);
        if(!holds())return true;
        if(step==Step::Uncertain || interrupted || returnStarted)return false;
        if(!softwareStopped)return problem(Issue::InUse);
        returnStarted=true;
        if(step==Step::Master && (!idle(h,master) || !write(h,master,memory,Step::Memory)))return false;
        return step==Step::Memory && idle(h,memory) && write(h,memory,off,Step::Returned);
    }
};
static_assert(sizeof(Lease)<=160,"bounded command audit");
}
