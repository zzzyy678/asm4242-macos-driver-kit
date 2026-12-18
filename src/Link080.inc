    // Only for a fresh upstream probe after a known previous use or boot
    // departure. No timer, secondary-bus reset, rescan or slot status ack.
    struct Sample080 {
        uint16_t control,link,slot,power;
        bool disabled()const{
            return control==0xc10 && link==0x1011 && !slot && !(power&0x8003);
        }
        bool same(const Sample080 &x)const{
            return control==x.control && link==x.link && slot==x.slot && power==x.power;
        }
        static Sample080 read(IOPCIDevice *p){
            return {p->configRead16(0x90),p->configRead16(0x92),p->configRead16(0x9a),p->configRead16(0x74)};
        }
    };
    __attribute__((noinline)) bool link080(const PeerScope061::Parents &path,const PeerScope061::Remote &r,
        IOService *c,IOService *n,ASM4242PollHAL *hal,IOPCIDevice *uhi,
        const PeerOffer060::Host &h,const PeerOffer060::Peer &peer,unsigned used,const Poll029::Bridge046 &net){
        using namespace PeerOffer060;
        auto &d=hal->dual078;
        auto &t=d.trace080;
        const unsigned i=unsigned(h.slot-1);
        const unsigned departed=hal->reservation.departed048();
        d.save(t.result,1); d.save(t.port,i+1);
        d.save(t.before,0xffff);d.save(t.after,0xffff);d.save(t.link,0xffff);
        d.save(t.slot,0xffff);d.save(t.pm,0xffff);
        if(i>=2 || !((used|departed)&(1u<<i)) || !h.vanished073 || d.read(d.state)!=d.Busy ||
           hal->getProperty("ASMLink080")!=kOSBooleanTrue)return false;
        PeerScope061::Parents chain(uhi);
        chain.next();chain.next();auto owner=chain.next();
        if(!owner || owner->getRegistryEntryID()!=hal->reservation.identity(11) || !chain.valid())return false;
        PeerScope061::List list(owner);
        while(auto child=list.next()){
            if(child->getRegistryEntryID()!=h.id[PCI])continue;
            auto p=OSDynamicCast(IOPCIDevice,child);
            if(!p)return false;
            auto ready=[&](){
                return PeerScope061::connection(p,owner) && p->getDeviceNumber()==i && !p->getFunctionNumber() &&
                    p->getPowerState()==2 && !p->getBusyState() && p->configRead32(0)==0x24231b21 &&
                    p->configRead32(8)>>8==0x060400 && p->configRead8(0x70)==1 &&
                    p->configRead8(0x80)==0x10 && p->configRead16(0x82)==0x162 &&
                    p->configRead32(0x8c)==Scope038::board053[4+i].link &&
                    p->configRead32(0x94)==0x40060;
            };
            if(!ready())return false;
            auto a=Sample080::read(p);
            d.save(t.before,a.control);d.save(t.link,a.link);d.save(t.slot,a.slot);d.save(t.pm,a.power);
            if(!a.disabled()){
                d.save(t.result,a.control==0xc00?2:3);
                return a.control==0xc00 && a.link==0x1011 && !a.slot && !(a.power&0x8003);
            }
            auto &x=i?hal->choice078:hal->choice056;
            auto &y=i?hal->choice056:hal->choice078;
            auto v=x.view(),w=y.view();
            const auto &log=PortTrace037::log;
            if(!PeerScope061::confirm(c,n,hal,uhi,hal->reservation,v,r,h,peer,false,&w,used,&net) ||
               !PeerScope061::List::emptyOrOnly(r.port,this) || !PeerScope061::absent(r.port) ||
               !PeerScope061::vacant048(p,i,departed) || !hal->confirm046(net) ||
               !path.valid() || !chain.valid() || isInactive() || getProvider()!=r.port ||
               !ready() || !a.same(Sample080::read(p)) || x.state()!=v.word || y.state()!=w.word ||
               log.count() || log.corrupt() || log.lost() || p->isInactive() ||
               d.read(d.state)!=d.Busy || p->configRead16(0x90)!=a.control || !hal->confirm046(net) || d.read(d.state)!=d.Busy){
                d.save(t.result,4);return false;
            }
            // Recheck the online sibling after the final configuration
            // read, without touching its PCI registers or holding a lock.
            if(net.pci && (!PeerScope061::confirm(c,n,hal,uhi,hal->reservation,v,r,h,peer,false,&w,used,&net) ||
               !path.valid() || !chain.valid() || !hal->confirm046(net) ||
               d.read(d.state)!=d.Busy || p->isInactive())){
                d.save(t.result,4);return false;
            }
            // Single 16-bit control access. Never write adjacent Link Status.
            p->configWrite16(0x90,uint16_t(a.control & ~0x10u));
            d.save(t.writes,d.read(t.writes)+1);
            auto after=p->isInactive()?0xffffu:p->configRead16(0x90);
            d.save(t.after,after);
            d.save(t.result,after==0xc00?5:6);
            return after==0xc00 && d.read(d.state)==d.Busy && path.valid() && chain.valid();
        }
        return false;
    }
