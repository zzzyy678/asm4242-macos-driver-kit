#pragma once
#include <stdint.h>
#include "Identity085.hpp"

// Optional diagnostic for one selected ASM4242 port. This object contains
// no kernel pointers and can never activate, terminate or rematch a driver.
// An approved decision only lets our own client decline one upstream probe.
// Each slot has a single immutable publication. Neither slot is recycled.
namespace PeerOffer060 {
using U=uint64_t;
constexpr U maxID=(U(1)<<62)-1, closed=U(1)<<63;
constexpr U nanosecondLimit=(U(1)<<63)-1, duration=60000000000ULL;

enum Key:unsigned {
    Control,Manager,NHI,HAL,UHI,Root,Upstream,Lane,Down,Apple,PCI,Bus,
    OtherDown,Protected,OtherPCI,OtherBus,Width
};
enum Mode:U { None, Inspect, Connect, Reconnect };
enum Stage:U { Idle, Writing, Open, Checking, Observed, Offered, Refused, Expired };
enum Why:U { OK, InvalidChain, HostChanged, DifferentBox, ReusedNode, OutOfTime, LateChange, WrongPort,
             StaleAssociation, ResourceChange, WrongModel, NoOwner, ForeignActivity };
struct Host {
    U slot,id[Width],rootUID;
    bool vanished073=false;
    bool valid() const {
        if(!Identity085::hostUID(rootUID) || (slot!=1 && slot!=2))return false;
        for(unsigned i=0;i<Width;++i){
            if(!id[i] || id[i]>maxID)return false;
            for(unsigned j=0;j<i;++j)if(id[i]==id[j])return false;
        }
        return true;
    }
    bool same(const Host &b)const{
        return vanished073==b.vanished073 && hardware073(b);
    }
    bool hardware073(const Host &b)const{
        if(slot!=b.slot || rootUID!=b.rootUID)return false;
        for(unsigned i=0;i<Width;++i)if(id[i]!=b.id[i])return false;
        return true;
    }
    bool foreign(U n)const{
        if(!n || n>maxID)return false;
        for(U v:id)if(v==n)return false;
        return true;
    }
};
// Properties which can be read BEFORE the storage tunnel exists. This UID
// identifies the USB4 enclosure, not the NVMe drive installed inside it.
struct Peer {
    U port,router,wrapper,uid,route,model;
    U topology=0;
    bool sameDevice(const Peer &b)const{return uid==b.uid && model==b.model && topology==b.topology;}
    bool contains(U v)const{return v && (v==port || v==router || v==wrapper);}
    bool overlaps(const Peer &b)const{return contains(b.port)||contains(b.router)||contains(b.wrapper);}
    Why match(const Host &h)const{
        if(!model || !Identity085::peerUID(uid) || uid==h.rootUID)return DifferentBox;
        if(route!=2*h.slot-1)return WrongPort;
        if(port==router || port==wrapper || router==wrapper || !h.foreign(port) ||
            !h.foreign(router) || (wrapper && !h.foreign(wrapper)))return InvalidChain;
        return OK;
    }
};
struct View {
    U state,mode,issued,until,time,reason,slot,port,router,wrapper;
};
class Ticket {
    static_assert(__atomic_always_lock_free(sizeof(U),nullptr));
    alignas(8) U word=Idle;
    // Invariant: values below are only accessed after the matching
    // acquire and are never modified by their writer after publication.
    Host owner{};
    Mode kind=None;
    U issued=0,until=0;
    Peer proof{};
    U observed=0;
    Why reason=OK;
    bool move(U from,U to){
        return __atomic_compare_exchange_n(&word,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    }
    bool inTime(U t)const{return t>=issued && t<until;}
    friend class Session;
    bool arm(Mode m,const Host &h,U now){
        if(!h.valid() || (h.vanished073 && m!=Reconnect) || !now || now>nanosecondLimit-duration ||
           (m!=Connect && m!=Reconnect && m!=Inspect) || !move(Idle,Writing))return false;
        owner=h;kind=m;issued=now;until=now+duration;
        return move(Writing,Open);
    }
    void close(){__atomic_fetch_or(&word,closed,__ATOMIC_ACQ_REL);}
    void expire(U now){
        if(state()==Open && !inTime(now))move(Open,Expired);
    }
    // Claim before reading any mutable registry data. A competing probe
    // cannot take this same offer. If it overlaps a check, close that check.
    bool start(U now){
        if(!move(Open,Checking)){
            move(Checking,Checking|closed);
            return false;
        }
        if(inTime(now))return true;
        move(Checking,Expired);
        return false;
    }
    bool decide(Why why,const Host &h,const Peer &peer,U startTime,U now,const Ticket *previous){
        if(state()!=Checking)return false;
        if(!inTime(now) || now<startTime || !inTime(startTime))why=OutOfTime;
        if(why==OK && !owner.same(h))why=HostChanged;
        if(why==OK)why=peer.match(owner);
        if(why==OK && previous && (previous->state()!=Offered || previous->proof.overlaps(peer)))why=ReusedNode;
        if(why==OK && previous && !previous->proof.sameDevice(peer))why=DifferentBox;
        reason=why;observed=now;
        if(why==OK)proof=peer;
        const U next=why!=OK?Refused:(kind==Inspect?Observed:Offered);
        return move(Checking,next) && next==Offered;
    }
public:
    Ticket()=default;
    Ticket(const Ticket &)=delete;
    Ticket &operator=(const Ticket &)=delete;
    U state()const{return __atomic_load_n(&word,__ATOMIC_ACQUIRE);}
    View read()const{
        const U w=state(),s=w&~closed;
        View v{w,0,0,0,0,0,0,0,0,0};
        if(s>=Open){
            v.mode=kind;v.issued=issued;v.until=until;v.slot=owner.slot;
        }
        if(s==Offered || s==Observed || s==Refused){
            v.reason=reason;v.time=observed;v.port=proof.port;v.router=proof.router;v.wrapper=proof.wrapper;
        }
        if(s==Expired)v.reason=OutOfTime;
        return v;
    }
};
// A check can only be finished by its successful starter. This RAII token
// is stack-local to a single probe. Abandoning it leaves the offer unusable.
class Session;
class Attempt {
    friend class Session;
    Session *source=nullptr;
    U startTime=0;
    unsigned index=0;
public:
    Attempt()=default;
    Attempt(const Attempt &)=delete;
    Attempt &operator=(const Attempt &)=delete;
    bool active()const{return source!=nullptr;}
    bool reconnect073()const{return active() && index==1;}
    ~Attempt();
};
class Session {
    Ticket tickets[2]{};
    friend class Attempt;
    void abandon(Attempt &a){
        if(a.source==this){tickets[a.index].close();a.source=nullptr;}
    }
public:
    Session()=default;
    Session(const Session &)=delete;
    Session &operator=(const Session &)=delete;
    void close(){
        // Close the potentially usable second offer first. Reconnect
        // cannot be armed or finished after that point.
        tickets[1].close();tickets[0].close();
    }
    void expire(U now){tickets[0].expire(now);tickets[1].expire(now);}
    View view(unsigned i)const{return i<2?tickets[i].read():View{};}
    // Trusted host and clean-slot observations are supplied by the gated
    // caller. The challenge is a boot-local freshness check, not authority.
    bool arm(Mode mode,const Host &h,U now,U challenge,U supplied){
        if(!challenge || challenge!=supplied || now<challenge)return false;
        if(mode==Inspect || mode==Connect)return tickets[0].arm(mode,h,now);
        const auto &a=tickets[0];
        if(mode!=Reconnect || a.state()!=Offered || a.kind!=Connect || now<=a.observed ||
           a.owner.vanished073 || !h.hardware073(a.owner))return false;
        return tickets[1].arm(mode,h,now);
    }
    bool begin(Attempt &a,U now){
        if(a.active())return false;
        const unsigned i=tickets[0].state()==Offered?1:0;
        if(!tickets[i].start(now))return false;
        a.source=this;a.startTime=now;a.index=i;
        return true;
    }
    bool complete(Attempt &a,Why why,const Host &h,const Peer &p,U now){
        if(a.source!=this)return false;
        a.source=nullptr;
        return tickets[a.index].decide(why,h,p,a.startTime,now,a.index?&tickets[0]:nullptr);
    }
};
inline Attempt::~Attempt(){if(source)source->abandon(*this);}
static_assert(sizeof(Session)<=512 && sizeof(Host)<=152 && sizeof(Attempt)<=24);
} // namespace PeerOffer060
