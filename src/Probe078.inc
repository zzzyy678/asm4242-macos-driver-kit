#include "Link080.inc"
    // Upstream matching can precede the host down-adapter callbacks.
    // Decline our probe once for this pre-existing PCIe route only. The
    // controller loop checks Apple's actual bidirectional association later.
    __attribute__((noinline)) bool bootOffer048(const PeerScope061::Parents &path,
            const PeerScope061::Remote &r,IOService *c,IOService *n,
            ASM4242PollHAL *hal,IOPCIDevice *uhi,unsigned slot){
        using namespace PeerOffer060;
        auto &d=hal->dual078;
        const unsigned i=slot-1;
        auto fail=[&](unsigned why){d.save(d.bootReason[i],why);d.close();return false;};
        auto &choice=i?hal->choice078:hal->choice056;
        auto live=[&](){
            if(d.read(d.state)!=d.Cold || !path.valid() || isInactive() || getProvider()!=r.port ||
               !uhi->isOpen(hal) || !PeerScope061::nativeFlags(uhi) ||
               uhi->getProperty("ASMNativeReady")!=kOSBooleanTrue || uhi->getProperty("Stage2_CM_Mode") ||
               !choice.bootOwner048(c->getRegistryEntryID(),n->getRegistryEntryID(),
                   hal->getRegistryEntryID(),uhi->getRegistryEntryID(),Poll029::ns()))return false;
            auto v=choice.view();
            return v.slot==slot && v.pci==hal->reservation.identity(4+i) &&
                v.bridge==hal->reservation.identity(12+i) &&
                PeerScope061::named(r.root,"IOThunderboltSwitchUSB4") &&
                same(r.root,"Vendor ID",0x174c) && same(r.root,"Device ID",0x2428) &&
                same(r.root,"Route String",0) && same(r.root,"Depth",0) &&
                Identity085::hostUID(PeerScope061::value(r.root,"UID")) &&
                PeerScope061::portType(r.five,2) && same(r.five,"Port Number",5) &&
                PeerScope061::portType(r.lane,1) && same(r.lane,"Lane",1) &&
                Poll029::textIs(r.lane,"Socket ID",i?"2":"1") &&
                PeerScope061::List::emptyOrOnly(r.lane,r.first()) &&
                PeerScope061::List::emptyOrOnly(r.port,this) && same(this,"Adapter Type",up);
        };
        Peer previous{};
        for(unsigned step=0;step<2;++step){
            if(!live())return fail(1);
            Peer peer{};
            const auto why=r.observe(slot,peer);
            if(why!=OK)return fail(10+unsigned(why));
            if(peer.route!=2*slot-1 || peer.uid==PeerScope061::value(r.root,"UID") ||
               !peer.router || !peer.port || peer.router==peer.port ||
               (step && (!previous.sameDevice(peer) || previous.port!=peer.port ||
                         previous.router!=peer.router || previous.wrapper!=peer.wrapper)))return fail(2);
            if(!PeerScope061::bootPCI048(uhi,hal->reservation,i))return fail(3);
            previous=peer;
        }
        auto &log=PortTrace037::log;
        if(!live() || !PeerScope061::absent(r.port) || log.count() || log.lost() || log.corrupt() ||
           !hal->reservation.publishBoot(i,previous))return fail(4);
        return d.read(d.state)==d.Cold;
    }
    __attribute__((noinline)) bool yield078(const PeerScope061::Parents &path,const PeerScope061::Remote &r,
            IOService *c,IOService *n,ASM4242PollHAL *hal,IOPCIDevice *uhi){
        using namespace PeerOffer060;
        auto &d=hal->dual078;
        const auto lane=PeerScope061::value(r.lane,"Port Number");
        const unsigned slot=lane==1?1:lane==3?2:0;
        if(slot && d.read(d.state)==d.Cold &&
           (hal->reservation.attachedMask()&(1u<<(slot-1))))
            return bootOffer048(path,r,c,n,hal,uhi,slot);
        if(!d.begin())return false;
        // Diagnostic only. Distinguish no live upstream match from a probe
        // that arrived but failed identity, vacancy or link verification.
        if(slot && (hal->reservation.attachedMask()&(1u<<(slot-1)))){
            auto &attempts=d.bootProbes048[slot-1];
            const unsigned total=d.read(attempts);
            if(total!=~0U)d.save(attempts,total+1);
        }
        auto &a=slot==1?hal->choice056:hal->choice078;
        auto &b=slot==1?hal->choice078:hal->choice056;
        const auto choice=a.view(),sibling=b.view();
        const auto used=d.read(d.used);
        Host h{};Peer p{};Poll029::Bridge046 net{};
        Why why=slot?r.observe(slot,p):WrongPort;
        if(why==OK)why=d.identify047(slot,p);
        if(why==OK){
            net.prior=d.peer047[2-slot];
            net.side=3-slot;
            net.expectedLane=d.baseline[2-slot].id[Lane];
            net.incoming=p.uid;
            // A fresh router on the same lane may arrive between reports.
            // identify047 requires two vacancies for a replacement device.
            // A candidate still has to pass full live PCI vacancy below.
            net.retired048=hal->reservation.attachedMask() &
                (used | d.read(d.bootVacant048) | (1u<<(slot-1)));
        }
        if(why==OK)why=PeerScope061::snapshot(nullptr,c,n,hal,uhi,hal->reservation,choice,&r,h,false,&sibling,used,&net);
        // Preserve the first selected-port sample even when vacancy fails
        // before link080. Zero port means no live control read was reached.
        d.save(d.sample048.port,0);
        d.save(d.sample048.control,net.selected.control);
        d.save(d.sample048.link,net.selected.link);
        d.save(d.sample048.slot,net.selected.slot);
        d.save(d.sample048.pm,net.selected.pm);
        d.save(d.sample048.port,net.selected.port);
        if(why==OK && net.link && !hal->sameRings061(false,&net,&net.rings))why=ForeignActivity;
        if(why==OK && !h.hardware073(d.baseline[slot-1]))why=HostChanged;
        if(why==OK)why=p.match(h);
        auto s=r.port;
        const auto &j=PortTrace037::log;
        if(why==OK && (!PeerScope061::List::emptyOrOnly(s,this) ||
            !same(s,"Adapter Type",up) || !same(this,"Adapter Type",up) ||
            !PeerScope061::confirm(c,n,hal,uhi,hal->reservation,choice,r,h,p,false,&sibling,used,&net) ||
            !PeerScope061::List::emptyOrOnly(s,this) || !path.valid() || isInactive() || getProvider()!=s ||
            a.state()!=choice.word || b.state()!=sibling.word ||
            !a.ours061(h.id[Manager],h.id[NHI],h.id[HAL],h.id[UHI]) ||
            !b.ours061(h.id[Manager],h.id[NHI],h.id[HAL],h.id[UHI]) ||
            !PeerScope061::absent(s) || !hal->confirm046(net) ||
            j.count() || j.corrupt() || j.lost()))why=LateChange;
        // A departed firmware path can leave the same disabled bridge
        // as a previous offer. Keep actual peer/session history separate.
        if(why==OK && ((used|hal->reservation.departed048()|net.retired048)&(1u<<(slot-1))) && h.vanished073 &&
           hal->getProperty("ASMLink080")==kOSBooleanTrue &&
           !link080(path,r,c,n,hal,uhi,h,p,used,net))why=LateChange;
        if(why==OK && !hal->confirm046(net))why=LateChange;
        if(why==OK && net.link)d.save(d.network,d.read(d.count)+1);
        if(why==OK && net.pci)d.save(d.dual047,d.read(d.count)+1);
        return d.finish(why,p,slot);
    }
