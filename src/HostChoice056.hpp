#pragma once
#include <stdint.h>

// Decision made by this driver's own probe only. No callback can select a
// foreign client, veto Apple's matching or make an Apple tunnel appear.
// The HAL owns this object. All competing probes retain that particular HAL.
// No address, pointer or caller-supplied object is stored in the choice.
namespace HostChoice056 {
using U=uint64_t;
constexpr U Closed=U(1)<<62,Taken=U(1)<<63,Mask=Closed-1;
enum Stage:U { Idle=0, Writing=1, Pending=2, Open=3 };
struct Owner {
    U controller,nhi,hal,uhi,pci,bridge;
    bool valid() const {
        const U fields[]={controller,nhi,hal,uhi,pci,bridge};
        for(unsigned i=0;i<6;++i){
            if(!fields[i] || fields[i]>Mask)return false;
            for(unsigned j=0;j<i;++j)if(fields[j]==fields[i])return false;
        }
        return true;
    }
    bool same(U a,U b,U c,U d) const {
        return a==controller && b==nhi && c==hal && d==uhi;
    }
    bool distinct(U a) const {
        return a && a<=Mask && a!=controller && a!=nhi && a!=hal && a!=uhi && a!=pci && a!=bridge;
    }
};
struct View { U word,slot,pci,bridge; };
struct Choice {
private:
    alignas(8) U word=Idle;
    // Fields are written once. A reader may touch them only after an
    // acquire of Pending, Open or Taken. Closed|Writing never exposes them.
    Owner owner{};
    U socket=0,first=0,deadline=0;
    bool move(U from,U to){
        return __atomic_compare_exchange_n(&word,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    static bool visible(U v){
        const U s=v&~Closed;
        return s==Pending || s==Open || (s&Taken);
    }
public:
    U state()const{return __atomic_load_n(&word,__ATOMIC_ACQUIRE);}
    bool reserve(U slot,Owner ids,U now,U until){
        if((slot!=1 && slot!=2) || !ids.valid() || !now || until<=now ||
           until-now>10000000000ULL || !move(Idle,Writing))return false;
        owner=ids;socket=slot;first=now;deadline=until;
        return move(Writing,Pending);
    }
    // Only after the normal Apple PM path has reached poweredStart().
    void open(){move(Pending,Open);}
    // Terminal. If a claim won the race preserve its port ID for diagnosis.
    void close(){__atomic_fetch_or(&word,Closed,__ATOMIC_ACQ_REL);}
    void expire(U now){
        if(state()==Open && (now<first || now>=deadline))move(Open,Open|Closed);
    }
    // Even on metadata drift a previously selected, retained local
    // controller is still ours to protect. A match here can only hold.
    bool bootOwner048(U controller,U nhi,U hal,U uhi,U now)const{
        const U w=state();
        return (w==Open || ((w&Taken) && !(w&Closed))) && now>=first && now<deadline &&
               owner.same(controller,nhi,hal,uhi);
    }
    bool ours061(U controller,U nhi,U hal,U uhi)const{
        return (state()&Taken) && owner.same(controller,nhi,hal,uhi);
    }
    View view()const{
        const U w=state();
        if(!visible(w))return {w,0,0,0};
        return {w,socket,owner.pci,owner.bridge};
    }
    bool take(U slot,U controller,U nhi,U hal,U uhi,U port,U router,U parent,U now){
        if(state()!=Open || slot!=socket || !owner.same(controller,nhi,hal,uhi) ||
           !owner.distinct(port) || !owner.distinct(router) || !owner.distinct(parent) ||
           port==router || port==parent || router==parent || now<first || now>=deadline)return false;
        return move(Open,Taken|port);
    }
};
static_assert(__atomic_always_lock_free(sizeof(U),nullptr),"single-word choice must be lock free");
static_assert(sizeof(Choice)==80,"private HAL tail");
}
