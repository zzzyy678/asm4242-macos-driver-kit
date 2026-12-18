    struct PeerCommand061 { PeerOffer060::Mode mode; uint64_t stamp; };
    // Only the privileged property handler can invoke this action. The
    // number denotes this boot's trial, and grants no privilege by itself.
    __attribute__((noinline)) IOReturn arm061(const PeerCommand061 &command){
        using namespace PeerOffer060;
        if(!wl || !wl->inGate() || wl->onThread() || !timerAttached || !gateAttached ||
           !chain() || !permitted(h->session) || !h->session.valid() || !h->queued || !h->lease.live() ||
           h->power.fault!=Fault::None || h->power.denied || h->denied() || !service.stats.ticks ||
           service.stats.invalid || h->pm.timerLost || c->getBusyState() || n->getBusyState() || h->getBusyState())
            return kIOReturnNotReady;
        auto &trial=h->peer061;
        // A retry must not walk the PCI tree. This does not claim a ticket.
        // The atomic arm below remains the authority under concurrent close.
        if(trial.view(command.mode==Reconnect?1:0).state!=PeerOffer060::Idle)
            return kIOReturnNotReady;
        const U challenge=command.mode==Reconnect?trial.view(0).time:h->power.deadline;
        if(!challenge || command.stamp!=challenge || Poll029::ns()<challenge)return kIOReturnNotReady;
        const auto choice=h->choice056.view();
        PeerOffer060::Host board{};
        auto why=PeerScope061::snapshot(this,c,n,h,h->provider(),h->reservation,choice,nullptr,board,command.mode==Reconnect && trial.view(0).state==Offered);
        if(why==OK && (!chain() || !permitted(h->session) || !h->queued ||
                       !h->choice056.ours061(board.id[Manager],board.id[NHI],board.id[HAL],board.id[UHI]) ||
                       h->choice056.state()!=choice.word || PortTrace037::log.count()!=1 ||
                       !h->sameRings061(command.mode!=Reconnect)))why=LateChange;
        if(why!=OK){number("ASM061Preflight",unsigned(why));return kIOReturnNotReady;}
        if(!trial.arm(command.mode,board,Poll029::ns(),challenge,command.stamp))return kIOReturnNotReady;
        number("ASM061Preflight",0);
        report061();
        return kIOReturnSuccess;
    }
    static IOReturn peerAction061(OSObject *client,void *args,void *,void *,void *){
        auto data=static_cast<const PeerCommand061 *>(args);
        return data?static_cast<ASM4242PollControl *>(client)->arm061(*data):kIOReturnBadArgument;
    }
    __attribute__((noinline)) IOReturn select061(OSDictionary *d){
        using namespace PeerOffer060;
        if(!d || d->getCount()!=1 || isInactive() || !gate || !wl || wl->onThread() || wl->inGate())
            return kIOReturnNotReady;
        Mode mode=Inspect;
        OSObject *v=d->getObject("ASMInspectEnclosure040");
        if(!v){mode=Connect;v=d->getObject("ASMConnectEnclosure040");}
        if(!v){mode=Reconnect;v=d->getObject("ASMReconnectEnclosure040");}
        auto token=OSDynamicCast(OSNumber,v);
        if(!token || !token->unsigned64BitValue())return kIOReturnBadArgument;
        PeerCommand061 cmd{mode,token->unsigned64BitValue()};
        return gate->runAction(peerAction061,&cmd);
    }
    __attribute__((noinline)) void report061(){
        using namespace PeerOffer060;
        auto &s=h->peer061;
        s.expire(Poll029::ns());
        const auto a=s.view(0),b=s.view(1);
        const auto current=h->choice056.state();
        number("ASM061Challenge",(current&HostChoice056::Taken) && !(current&HostChoice056::Closed)?h->power.deadline:0);
        number("ASM061AState",a.state&~closed);number("ASM061BState",b.state&~closed);
        number("ASM061AClosed",!!(a.state&closed));number("ASM061BClosed",!!(b.state&closed));
        number("ASM061AMode",a.mode);number("ASM061BMode",b.mode);
        number("ASM061AIssued",a.issued);number("ASM061BIssued",b.issued);
        number("ASM061AUntil",a.until);number("ASM061BUntil",b.until);
        number("ASM061AAt",a.time);number("ASM061BAt",b.time);
        number("ASM061AResult",a.reason);number("ASM061BResult",b.reason);
        number("ASM061ASocket",a.slot);number("ASM061BSocket",b.slot);
        number("ASM061APort",a.port);number("ASM061BPort",b.port);
        number("ASM061ARouter",a.router);number("ASM061BRouter",b.router);
        number("ASM061AWrapper",a.wrapper);number("ASM061BWrapper",b.wrapper);
    }
