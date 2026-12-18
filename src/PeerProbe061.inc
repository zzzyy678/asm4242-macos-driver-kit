    // A changed mode label must not give up the upstream hold on the
    // exact previously selected HAL/controller chain. Never accept an
    // unrelated controller on class name or properties alone.
    __attribute__((noinline)) bool protect061(IOService *s){
        if(!named(s,"IOThunderboltPort") || isInactive() || getProvider()!=s ||
           !same(this,"Adapter Type",up) || !same(s,"Adapter Type",up))return false;
        PeerScope061::Parents path(s);
        for(unsigned i=0;i<7;++i){
            auto c=path.next();
            if(!c)return false;
            if(!Poll029::exact(c,"IOThunderboltController",0x198))continue;
            auto n=path.next();auto a=path.next();auto p=path.next();
            auto h=OSDynamicCast(ASM4242PollHAL,a);
            if(!h || !OSDynamicCast(IOPCIDevice,p) ||
               !Poll029::exact(n,"AppleThunderboltNHI",Poll029::Q::nhiSize) ||
               !Poll029::exact(h,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) ||
               !h->choice056.ours061(c->getRegistryEntryID(),n->getRegistryEntryID(),
                                       h->getRegistryEntryID(),p->getRegistryEntryID()) ||
               !path.valid() || isInactive() || getProvider()!=s)return false;
            h->peer061.close();h->dual078.close();
            return true;
        }
        return false;
    }
#include "Probe078.inc"
    // Reached only after the standard upstream match. Hold every parent
    // through this decision. We never ask IOKit to match a service again.
    __attribute__((noinline)) bool yield061(IOService *s){
        using namespace PeerOffer060;
        if(!s || isInactive() || getProvider()!=s)return false;
        PeerScope061::Parents path(s);
        PeerScope061::Remote r{};
        r.port=s;r.router=path.next();r.lane=path.next();r.root=path.next();
        if(PeerScope061::named(r.root,"IOThunderboltPort")){
            r.wrapper=r.lane;r.lane=r.root;r.root=path.next();
        }
        r.five=path.next();
        auto manager=path.next();auto nhi=path.next();
        auto owner=path.next();auto device=path.next();
        auto hal=OSDynamicCast(ASM4242PollHAL,owner);
        auto uhi=OSDynamicCast(IOPCIDevice,device);
        if(!hal || !uhi || !path.valid())return false;
        if(hal->choice078.state()!=HostChoice056::Idle)
            return yield078(path,r,manager,nhi,hal,uhi);
        Attempt attempt;
        auto &offers=hal->peer061;
        if(!offers.begin(attempt,Poll029::ns()))return false;
        const auto choice=hal->choice056.view();
        Host h{};Peer p{};
        Why why=r.observe(unsigned(choice.slot),p);
        if(why==OK)why=PeerScope061::snapshot(nullptr,manager,nhi,hal,uhi,hal->reservation,choice,&r,h,attempt.reconnect073());
        // probeCandidates attaches this client only for the duration
        // of probe. Require that parent link in both directions.
        if(why==OK && (!PeerScope061::List::emptyOrOnly(s,this) ||
                         !same(s,"Adapter Type",up) || !same(this,"Adapter Type",up) ||
                         !PeerScope061::confirm(manager,nhi,hal,uhi,hal->reservation,choice,r,h,p,attempt.reconnect073()) ||
                         !PeerScope061::List::emptyOrOnly(s,this) ||
                         !path.valid() || isInactive() || getProvider()!=s ||
                         hal->choice056.state()!=choice.word ||
                         !hal->choice056.ours061(h.id[Manager],h.id[NHI],h.id[HAL],h.id[UHI]) ||
                         !PeerScope061::absent(s) ||
                         PortTrace037::log.count()!=1 || !hal->sameRings061(false)))why=LateChange;
        if(!offers.complete(attempt,why,h,p,Poll029::ns()))return false;
        const auto &j=PortTrace037::log;
        if(j.count()!=1 || j.corrupt() || j.lost()){offers.close();return false;}
        return true;
    }
