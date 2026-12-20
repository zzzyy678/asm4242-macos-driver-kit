    bool automatic078=false;
    // Run off the work loop to let the existing commandSleep timer proof
    // complete. The retain keeps the loop and owner alive even after stop.
    static IOReturn wake078(OSObject *client,void *,void *,void *,void *){
        auto s=static_cast<ASM4242PollControl *>(client);
        if(!s->automatic078 || !s->chain() || !s->gateAttached || !s->timerAttached ||
           s->h->getProperty("ASMAutoDual078")!=kOSBooleanTrue)return kIOReturnNotReady;
        auto rc=s->once(3);
        if(s->chain())s->number("ASM078WakeResult",uint32_t(rc));
        return rc;
    }
    static void start078(void *owner078,void *token){
        auto s=static_cast<ASM4242PollControl *>(owner078);
        s->wl->runAction(wake078,s);
        thread_call_free(static_cast<thread_call_t>(token));
        s->release();
    }
    void schedule078(){
        auto job=thread_call_allocate_with_priority(start078,this,THREAD_CALL_PRIORITY_USER);
        if(!job){number("ASM078WakeResult",uint32_t(kIOReturnNoResources));return;}
        AbsoluteTime due;
        clock_interval_to_deadline(30000,kMillisecondScale,&due);
        retain();
        thread_call_enter1_delayed(job,job,due);
        number("ASM078DelayMS",30000);
    }
    __attribute__((noinline)) void ready078(){
        auto &d=h->dual078;
        if(d.read(d.state)!=d.Cold || !h->power.deadline || Poll029::ns()<h->power.deadline ||
           !permitted(h->session) || !h->session.valid() || !h->queued || !h->lease.live() ||
           h->power.fault!=Fault::None || h->power.denied || h->denied() || !service.stats.ticks ||
           service.stats.invalid || h->pm.timerLost || c->getBusyState() || n->getBusyState() || h->getBusyState())return;
        const HostChoice056::View ports[]={h->choice056.view(),h->choice078.view()};
        for(unsigned i=0;i<2;++i){
            PeerOffer060::Host host{};
            auto why=PeerScope061::snapshot(this,c,n,h,h->provider(),h->reservation,ports[i],nullptr,host,false,&ports[1-i]);
            if(why!=PeerOffer060::OK){d.save(d.reason,unsigned(why));return;}
            if(i && host.rootUID!=d.baseline[0].rootUID){
                d.save(d.reason,unsigned(PeerOffer060::HostChanged));return;
            }
            d.baseline[i]=host;
        }
        if(!h->sameRings061(true) || !chain() || h->choice056.state()!=ports[0].word ||
           h->choice078.state()!=ports[1].word || PortTrace037::log.count())return;
        // The two snapshots above proved the existing Apple bindings. Keep
        // their identities for normal replay and replacement checks without
        // manufacturing a hotplug offer or changing the startup receipt.
        for(unsigned i=0;i<2;++i)if(h->reservation.attachedMask()&(1u<<i)){
            auto peer=h->reservation.peerAtBoot(i);
            if(!peer || peer->match(d.baseline[i])!=PeerOffer060::OK){
                d.save(d.reason,unsigned(PeerOffer060::HostChanged));return;
            }
            d.peer047[i]=*peer;
        }
        d.save(d.reason,0);
        d.move(d.Cold,d.Ready);
    }
    void vacancy046(){
        auto &d=h->dual078;
        for(unsigned i=0;i<2;++i){
            const unsigned seq=d.read(d.offers047[i]);
            const unsigned bit=1u<<i;
            if(!seq && (h->reservation.attachedMask()&bit) && !(d.read(d.bootVacant048)&bit)){
                auto uhi=h->provider();
                if(d.read(d.state)!=d.Ready || !chain() || !permitted(h->session) ||
                   !uhi || !uhi->isOpen(h) || !PeerScope061::emptyLane046(c,d.baseline[i]) ||
                   !PeerScope061::bootVacant048(uhi,h->reservation,d.baseline[i],i) ||
                   !uhi->isOpen(h) || d.read(d.state)!=d.Ready || d.read(d.offers047[i])){
                    d.bootCandidate048&=~bit;continue;
                }
                if(d.bootCandidate048&bit)d.save(d.bootVacant048,d.read(d.bootVacant048)|bit);
                d.bootCandidate048|=bit;
                continue;
            }
            if(!seq || d.read(d.empty047[i])==seq)continue;
            if(d.read(d.state)!=d.Ready || !permitted(h->session) ||
               !PeerScope061::emptyLane046(c,d.baseline[i]) ||
               d.read(d.state)!=d.Ready || d.read(d.offers047[i])!=seq){
                d.candidate047[i]=0;continue;
            }
            if(d.candidate047[i]==seq){
                d.save(d.empty047[i],seq);
                if(d.read(d.count)==seq)d.save(d.vacant,seq);
            }
            d.candidate047[i]=seq;
        }
    }
    void report078(){
        auto &v=h->choice078;
        if(v.state()==HostChoice056::Open)v.expire(Poll029::ns());
        const auto b=v.view();
        number("ASM078Port2",b.word&HostChoice056::Taken?b.word&HostChoice056::Mask:0);
        number("ASM078Closed2",!!(b.word&HostChoice056::Closed));
        ready078();
        auto &d=h->dual078;
        vacancy046();
        number("ASM046VacantOffer",d.read(d.vacant));
        number("ASM046NetworkOffer",d.read(d.network));
        number("ASM047Offer1",d.read(d.offers047[0]));
        number("ASM047Offer2",d.read(d.offers047[1]));
        number("ASM047Vacant1",d.read(d.empty047[0]));
        number("ASM047Vacant2",d.read(d.empty047[1]));
        number("ASM047DualOffer",d.read(d.dual047));
        number("ASM048BootOffered",(h->reservation.peerAtBoot(0)?1u:0u)|(h->reservation.peerAtBoot(1)?2u:0u));
        number("ASM048BootVacant",d.read(d.bootVacant048));
        number("ASM048BootReprobed",h->reservation.attachedMask()&d.read(d.used));
        number("ASM048BootProbes1",d.read(d.bootProbes048[0]));
        number("ASM048BootProbes2",d.read(d.bootProbes048[1]));
        number("ASM048BootReason1",d.read(d.bootReason[0]));
        number("ASM048BootReason2",d.read(d.bootReason[1]));
        number("ASM048ProbePort",d.read(d.sample048.port));
        number("ASM048ProbeControl",d.read(d.sample048.control));
        number("ASM048ProbeLink",d.read(d.sample048.link));
        number("ASM048ProbeSlot",d.read(d.sample048.slot));
        number("ASM048ProbePM",d.read(d.sample048.pm));
        number("ASM078State",d.read(d.state));
        number("ASM078Offers",d.read(d.count));
        number("ASM078Used",d.read(d.used));
        number("ASM078Reason",d.read(d.reason));
        number("ASM080Port",d.read(d.trace080.port));
        number("ASM080Result",d.read(d.trace080.result));
        number("ASM080Before",d.read(d.trace080.before));
        number("ASM080After",d.read(d.trace080.after));
        number("ASM080Link",d.read(d.trace080.link));
        number("ASM080Slot",d.read(d.trace080.slot));
        number("ASM080Pm",d.read(d.trace080.pm));
        number("ASM080Writes",d.read(d.trace080.writes));
    }
