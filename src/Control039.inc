// This service has no network personality. It only attaches to the Apple
// controller whose provider is the exact local 25G241 NHI/Type4 pair.
class ASM4242PollControl final : public IOService {
    OSDeclareDefaultStructors(ASM4242PollControl)
    using Q=Poll029::Q;
    using S=Poll029::S;
    using Id=Poll029::Id;
    using Key=Poll029::Key;
    using Fault=Poll029::Fault;
    using Phase=Poll029::Phase;
    using Binding=Poll029::Binding;
    using Ring=Poll029::Ring;
    static constexpr unsigned target=128,expected=32767;
    ASM4242PollHAL *h=nullptr;
    IOService *n=nullptr,*c=nullptr;
    IOWorkLoop *wl=nullptr;
    IOTimerEventSource *timer=nullptr;
    IOCommandGate *gate=nullptr;
    bool timerAttached=false,gateAttached=false,stopping=false,waiting=false;
    unsigned samples=0,flags=0,standbyWaits=0;
    Id first=0,prior=0,longest=0,proofNS=0,firings=0,lastPublished=0,maxGap=0;
    Poll029::Service service{};
    asm_native::Activation activation{};
    static bool exact(IOService *obj,const char *name){
        return obj && !obj->isInactive() && !strcmp(obj->getMetaClass()->getClassName(),name);
    }
    bool chain()const{
        return wl && wl->inGate() && !stopping && !isInactive() && getProvider()==c &&
            Poll029::exact(c,"IOThunderboltController",0x198) && c->getProvider()==n &&
            Poll029::exact(n,"AppleThunderboltNHI",Q::nhiSize) && n->getProvider()==h &&
            Poll029::exact(h,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) &&
            c->getWorkLoop()==wl && n->getWorkLoop()==wl && h->getWorkLoop()==wl &&
            Q::field<const void *,0x90,0x198>(c)==wl && h->tied(n);
    }
    unsigned observe()const{
        if(!chain() || Poll029::Link076::accepted(c)!=Poll029::Link076::maxWidth)return 0;
        auto p=h->provider();
        if(!p || p->isInactive() || p->getProperty("ASMNativeReady")!=kOSBooleanTrue)return 0;
        auto parent=static_cast<AppleThunderboltHALType4 *>(h);
        unsigned bits=S::observe(n,Q::nhiSize,parent,sizeof(*parent),wl,pollOriginalIRQ);
        if(bits!=(S::core|S::Layout))return 0;
        constexpr unsigned H=Q::halSize;
        bits|=1U<<9;
        if(Q::field<const void *,0xa8,H>(h)==n && Q::field<const void *,0x180,H>(h)==p &&
           Q::field<const void *,0x88,H>(h)==p && Q::field<const void *,0x90,Q::nhiSize>(n)==c)
            bits|=1U<<10;
        if(!Q::field<Id,0x188,H>(h) && !Q::field<Id,0x190,H>(h) && !Q::field<Id,0x198,H>(h) &&
           !Q::field<Id,0x1a0,H>(h))bits|=1U<<11;
        if((Q::field<uint32_t,0x118,H>(h)&1) && Q::field<uint32_t,0x134,H>(h)==0x39640 &&
           Q::field<uint32_t,0x13c,H>(h)==0 && Q::field<uint32_t,0x140,H>(h)==0x19800 &&
           Q::field<uint32_t,0x144,H>(h)==0x8000 && Q::field<uint32_t,0x148,H>(h)==0x29800)
            bits|=1U<<12;
        if(!h->denied() && !Q::field<uint8_t,0x98,H>(h) && !Q::field<uint8_t,0x130,H>(h))
            bits|=1U<<13;
        if(Q::field<Id,0xe0,H>(h) && Q::field<const void *,0xe8,H>(h)==n &&
           Q::field<const void *,0xc8,H>(h))bits|=1U<<14;
        return bits;
    }
    bool preflight(){
        if(!chain() || observe()!=expected || !Poll029::Link076::valid(h) || !gateAttached || !timerAttached ||
           !gate || !timer || timer->getWorkLoop()!=wl || gate->getWorkLoop()!=wl ||
           h->getPowerState()!=0 || h->mapping || c->getBusyState() || n->getBusyState() ||
           h->getBusyState() || samples!=target || flags!=expected || h->denied())return false;
        auto p=h->provider();
        return p && h->picture().cold() && !p->getBusyState() && h->reservedAndIdle();
    }
    void number(const char *key,Id value){setProperty(key,value,64);}
    void coldReport(bool checked=false){
        if(chain())number("ASM076ControllerWidth",Poll029::Link076::accepted(c));
        number("ASMColdFlags",flags);number("ASMColdSamples",samples);
        number("ASMColdElapsedNS",prior>=first?prior-first:0);number("ASMColdMaxGapNS",longest);
        number("ASMColdWaits",standbyWaits);
        auto p=h->provider();
        if(!p || p->isInactive())return;
        const auto status=h->picture();
        const auto &cfg=status.cfg;
        number("ASMPCIStatus",status.status);number("ASMPCIExpress",status.express);
        number("ASMPCIBarUpper",status.map.upper);number("ASMPCIBarAligned",!(status.map.bar&0x3fff0));
        number("ASM036NHIBar",status.map.bar);
        number("ASMPCIAttached",status.sameOwner);
        number("ASMPCICommand",cfg.command);number("ASMPCIPMStatus",cfg.status);
        number("ASMPCIMSI",cfg.msi);number("ASMPCIMSIX",cfg.msix);
        number("ASMPCIPower",p->getPowerState());number("ASMPCIOpen",p->isOpen(h));
        number("ASMPCIBarType",p->configRead32(kIOPCIConfigBaseAddress0)&15);
        number("ASMPCIReady",status.cold());number("ASMEmptyTunnels",checked && !h->reservation.attachedMask());
        number("ASM048BootTunnels",h->reservation.attachedMask());
    }
#include "Publish037.inc"
#include "HostControl056.inc"
#include "PeerControl061.inc"
    void report(const char *stage){
        Poll029::Status out{};
        h->snapshot(out,service.flow,service.flows);
        const auto &p=h->power;
        const auto &s=service.stats;
        const auto &t=h->lease;
        const auto &v=h->reservation;
        number("ASM036BudgetReason",v.reason());number("ASM036BudgetChecks",v.samples());
        number("ASM036BudgetAccepted",v.accepted());
        number("ASM036BudgetRoot",v.identity(0));number("ASM036BudgetSwitch",v.identity(3));
        number("ASM036BudgetP0",v.identity(4));number("ASM036BudgetP1",v.identity(5));
        number("ASM036BudgetUSB",v.identity(16));number("ASM036BudgetNHI",v.identity(17));
        number("ASM035Events",h->trace.count);
        number("ASM035Gate",unsigned(h->trace.first));
        number("ASM035Deferred",h->pm.deferred);number("ASM035Waits",h->pm.waits);
        number("ASM035Pending",h->pm.pending);number("ASM035TimerLost",h->pm.timerLost);
        number("ASMPCIStep",unsigned(t.step));number("ASMPCIFirst",unsigned(t.first));
        number("ASMPCILast",unsigned(t.last));number("ASMPCIInterruption",t.interrupted);
        number("ASMPCIChanges",t.writes);number("ASMPCIVerified",t.verified);
        number("ASMPCIBefore",t.log(t.before));number("ASMPCIAsked",t.log(t.asked));
        number("ASMPCIAfter",t.log(t.after));number("ASMPCIScans",t.scans);
        number("ASMPCICurrent",t.command);number("ASMPCILastStatus",t.status);
        number("ASMPCILastExpress",t.express);number("ASMPCIBusyChannels",h->busyChannels);
        number("ASMPCIRetained",h->retained);
        number("ASMPollPhase",unsigned(p.phase));number("ASMPollFault",unsigned(p.fault));
        number("ASMPollProofNS",proofNS);number("ASMPollEntered",p.entered);
        number("ASMPollPMCount",p.pmCalls);number("ASMPollLastState",p.lastState);
        number("ASMPollDenied",h->denied()+p.denied);
        number("ASMPollModeID",out.mode);number("ASMPollAccessible",out.accessible);
        number("ASMPollMapped",out.mapped);number("ASMPollHops",out.hops);
        number("ASMPollMisc",out.miscValue);
        number("ASMPollPhysicalMask",out.hwMask[0]|(Id(out.hwMask[1])<<32));
        number("ASMPollWanted",out.wanted);number("ASMPollRunning",out.running);
        number("ASMPollWrites",out.io.forwarded);number("ASMPollReads",out.io.reads);
        number("ASMPollRequests",out.io.requests);number("ASMPollRejected",out.io.rejected);
        number("ASMPollFirstBad",out.io.firstBad);number("ASMPollFirstKind",out.io.firstKind);
        number("ASMPollFirings",firings);number("ASMPollMaxGapNS",maxGap);
        number("ASMPollTicks",s.ticks);number("ASMPollNested",s.nested);number("ASMPollImages",s.images);
        number("ASMPollInvalid",s.invalid);number("ASMPollReason",s.reason);
        number("ASMPollBadBit",s.lastInvalid);number("ASMPollWithdrawn",s.withdrawn);
        number("ASMPollStalled",s.stalled);number("ASMPollLate",s.late);
        number("ASMPollTx0",s.notified[0]);number("ASMPollRx0",s.notified[1]);
        number("ASMPollTxIP",s.notified[2]);number("ASMPollRxIP",s.notified[3]);
        number("ASMPollTXCP",s.lastCP[0]);number("ASMPollRXCP",s.lastCP[1]);
        number("ASMPollTXSW",s.lastSW[0]);number("ASMPollRXSW",s.lastSW[1]);
        number("ASMPollRetiredTX",s.retired[0]);number("ASMPollRetiredRX",s.retired[1]);
        number("ASMPollRetiredIPTX",s.ipTxRetired);
        if(service.flows.tick && !setProperty("ASM047Flows",static_cast<void *>(&service.flows),sizeof(service.flows)))
            number("ASM047FlowsLost",1);
        if(service.flow.tick && !setProperty("ASM034Flow",static_cast<void *>(&service.flow),sizeof(service.flow)))
            number("ASM034FlowLost",1);
        if(service.flow.tick){
            const auto &w=service.wait;
            // One coherent property. Readers must match tick, epoch, and
            // wait start to ASM034Flow. Clear the record on idle reports.
            Id sample[7]={service.flow.tick};
            if(service.waitCurrent()){
                sample[1]=w.epoch;sample[2]=w.since;sample[3]=w.device;
                sample[4]=w.posted;sample[5]=w.previous;sample[6]=w.available;
            }
            if(!setProperty("ASM042TxWait",static_cast<void *>(sample),sizeof(sample)))
                number("ASM042TxWaitLost",1);
            const auto &io=out.io;
            const auto &a=io.tx;
            const auto &b=io.rx;
            // Last frame starts, kept through detach. Submission deltas
            // count descriptors, not completed frames or flow credits.
            Id rings[]={service.flow.tick,io.starts,io.resets,io.resetFailures,
                io.posts,io.steps,io.single,
                a.order,a.hop,a.lifetime,a.asked,a.actual,a.posted,a.pdf,
                b.order,b.hop,b.lifetime,b.asked,b.actual,b.posted,b.pdf};
            if(!setProperty("ASM043Rings",static_cast<void *>(rings),sizeof(rings)))
                number("ASM043RingsLost",1);
            Id init[]={service.flow.tick,io.attempts,io.completed,io.failures};
            if(!setProperty("ASM044Init",static_cast<void *>(init),sizeof(init)))
                number("ASM044InitLost",1);
        }
        report056();
        if(automatic078)report078();
        report061();
        publishPorts037();
        setProperty("ASMPollStage",stage);
        lastPublished=Poll029::ns();
    }
    // Validate the immutable manager, array and per-hop ring each time.
    // Do not retain an unowned element across a call into another service.
    OSObject *lookup(Key k,void *&manager){
        if(!k.valid())return nullptr;
        auto m=Q::snapshot(n,Q::nhiSize,h);
        if(!m.tx || !m.rx || m.tx==m.rx)return nullptr;
        manager=k.rx()?m.rx:m.tx;
        if(!Poll029::kind(static_cast<OSObject *>(manager),
            k.rx()?"AppleThunderboltNHIReceiveRingManager":"AppleThunderboltNHITransmitRingManager",
            Q::managerSize))return nullptr;
        Ring layout{n,h,wl};
        auto obj=static_cast<const OSObject *>(layout.array(manager));
        if(!Poll029::kind(obj,"IOThunderboltArray",0x38))return nullptr;
        const auto array=OSDynamicCast(OSArray,obj);
        if(!array || array->getCount()!=Poll029::paths)return nullptr;
        auto r=array->getObject(k.hop());
        if(!Poll029::kind(r,k.rx()?"AppleThunderboltNHIReceiveRing":"AppleThunderboltNHITransmitRing",
            k.rx()?Ring::rxSize:Ring::txSize) || !layout.member(k,r))return nullptr;
        return r;
    }
    friend struct Poll029::Service;
    bool permitted(Binding b)const{
        return chain() && !h->pm.inside && !h->pm.pending && h->power.forward() && b.same(h->session) &&
               h->identity==n && h->getPowerState()==3;
    }
    uint64_t selected(){return h->selected();}
    Poll029::SampleResult sample(Binding b,Key k,Poll029::Image &v){return h->sample(b,k,v);}
    bool current(Key k,uint32_t epoch){return h->current(k,epoch);}
    bool shared(Binding b,Key k,Poll027::View &v){
        void *m=nullptr;
        auto r=lookup(k,m);
        if(!r || (k.rx() && k.hop()))return false;
        Ring layout{n,h,wl};
        return k.rx()?layout.view<true>(b,k,m,r,v):layout.view<false>(b,k,m,r,v);
    }
    bool notify(Binding b,Key k,uint32_t epoch){
        if(!permitted(b))return false;
        void *m=nullptr;
        auto r=lookup(k,m);
        if(!r || !h->current(k,epoch))return false;
        if(k.rx())pollRX(m,int(k.hop()));else pollTX(m,int(k.hop()));
        return true;
    }
    bool queue(){
        h->queued=timerAttached && !stopping && timer->setTimeoutUS(1000)==kIOReturnSuccess;
        return h->queued;
    }
#include "Auto078.inc"
    void standby(){
        // During boot a matched controller may still be busy. Never arm
        // anything here. Give matching a bounded chance to finish.
        const bool passed=preflight();
        coldReport(passed);
        if(!passed && standbyWaits<60 && chain() && observe()==expected){
            ++standbyWaits;
            report("waiting for standby prerequisites");
            if(timer->setTimeoutMS(1000)!=kIOReturnSuccess){
                h->finish(Fault::Timer);report("standby timeout unavailable");
            }
            return;
        }
        h->power.ready(passed);
        if(passed && automatic078)schedule078();
        report(passed?"0.4.8d10 standby verified":"standby prerequisites missing");
    }
    void cold(){
        if(samples==target){standby();return;}
        flags=observe();
        auto now=Poll029::ns();
        if(!samples)first=now;
        if(flags!=expected || (samples && now<prior)){
            h->power.ready(false);coldReport();report("standby check failed");return;
        }
        if(samples && now-prior>longest)longest=now-prior;
        prior=now;
        if(++samples<target){
            if(!queue()){h->finish(Fault::Timer);report("standby timer error");}
            return;
        }
        standby();
    }
    void run(){
        auto &power=h->power;
        const Id now=Poll029::ns();
        auto &pm=h->pm;
        // dispatchSync can release the loop inside the parent PM call.
        // No status publication, ownership probe, MMIO, manager access
        // or timer-driven teardown while the Apple call is on the stack.
        if(pm.inside){
            if(power.polling()){
                pm.defer(now);
                if(!queue())pm.timerLost=true;
            }
            return;
        }
        if(!chain()){
            h->finish(Fault::Owner,false);report("owner lost");return;
        }
        if(power.phase==Phase::Armed && now>=power.deadline){
            h->finish(Fault::DeadlinePM);report("power request expired");return;
        }
        if(!power.polling()){report("stopped");return;}
        const bool initial=power.forward() && pm.pending;
        if(initial){
            auto p=h->provider();
            const bool same=p && !p->isInactive() && p->isOpen(h) &&
                reinterpret_cast<Id>(p)==h->origin.owner && h->identity==n &&
                h->session.valid() && h->lease.live() && !h->denied() && h->getPowerState()==3;
            const auto action=same?pm.publication(power,p->getPowerState(),p->getDesiredPowerState(),now):
                                   PM035::Publication::Changed;
            if(action==PM035::Publication::Wait){
                if(pm.waits==1)h->event(Trace035::Event::ParentWait);
                if(!queue()){h->pauseStartup(Fault::Timer);report("parent timer failed");}
                return;
            }
            if(action==PM035::Publication::Expired){
                h->trace.reject(Trace035::Gate::Deadline);
                h->pauseStartup(Fault::DeadlinePM);report("parent publication expired");return;
            }
            if(action!=PM035::Publication::Ready){
                h->trace.reject(Trace035::Gate::Parent);
                h->lease.lost();
                h->finish(Fault::Owner);report("parent transition changed");return;
            }
        }
        if(prior && now>=prior && now-prior>maxGap)maxGap=now-prior;
        prior=now;
        ++firings;
        if(firings==1 || (power.forward() && (firings==16 || firings==128)))
            h->event(Trace035::Event::Timer);
        const bool publishing=initial || firings==1 || firings==16 || now-lastPublished>=1000000000ULL;
        if(power.forward()){
            if(initial || !service.stats.ticks || (firings&63)==1){
                if(!h->lease.live() || !h->lease.check(*h,PCI030::master)){
                    h->finish(Fault::Owner);report("PCI ownership changed");return;
                }
                if(!h->stillQuiet()){
                    h->drain(Fault::Mask);report("hardware state changed");return;
                }
                if(initial){
                    pm.pending=false;
                    h->event(Trace035::Event::Owner);
                }
            }
            service.sampleNS=now;
            service.poll(h->session,*this,publishing);
            if(service.stats.invalid || h->power.denied || h->denied()){h->peer061.close();h->dual078.close();}
        }
        if(stopping)return;
        if(!power.polling()){report("retired");return;}
        if(!queue()){h->finish(Fault::Timer,false);report("timer cancelled");return;}
        if(publishing)
            report(power.forward()?"polling":"waiting for power");
    }
    static void fired(OSObject *client,IOTimerEventSource *sender){
        auto self=static_cast<ASM4242PollControl *>(client);
        if(!self->wl || sender!=self->timer || !self->wl->inGate() || self->stopping ||
           !self->h || self->isInactive())return;
        self->h->queued=false;
        auto &power=self->h->power;
        if(power.phase==Phase::Cold){self->cold();return;}
        if(self->waiting){
            if(self->chain())power.timer();
            self->gate->commandWakeup(&self->waiting,true);
            return;
        }
        self->run();
    }
    IOReturn fail(Fault fault,const char *stage,IOReturn rc){
        h->finish(fault);
        timer->cancelTimeout();h->queued=false;
        report(stage);
        return rc;
    }
    IOReturn once(unsigned slot){
        if(slot>2 && !(automatic078 && slot==3))return kIOReturnBadArgument;
        auto &power=h->power;
        if(!wl || !wl->inGate() || wl->onThread() || power.phase!=Phase::Ready)return kIOReturnNotReady;
        if(!preflight()){
            power.finish(Fault::ColdCheck);
            if(chain())report("preflight changed since standby");
            return kIOReturnNotReady;
        }
        if(!activation.claim(true,true,true) || !power.wait())return kIOReturnNotReady;
        // Release the shared loop while waiting. The timeout covers the
        // probe only, never modify Apple command completions or deadlines.
        AbsoluteTime deadline;
        clock_interval_to_deadline(250,kMillisecondScale,&deadline);
        const auto then=Poll029::ns();
        waiting=true;
        if(!queue()){waiting=false;return fail(Fault::Timer,"probe timer failed",kIOReturnNoResources);}
        const int result=gate->commandSleep(&waiting,deadline,THREAD_ABORTSAFE);
        waiting=false;
        proofNS=Poll029::ns()-then;
        if(!power.proved(result==THREAD_AWAKENED && proofNS<250000000ULL && !h->queued) ||
           !preflight())return fail(Fault::BeforeMap,"gate or preflight failed",kIOReturnNotReady);
        Binding b{reinterpret_cast<Id>(n),then};
        if(!h->install(h->provider(),n,b))return fail(Fault::Map,"mapping or idle failed",kIOReturnNotReady);
        report("registering power");
        auto rc=h->registerDriver();
        if(rc!=kIOReturnSuccess)return fail(Fault::Enable,"enable failed",rc);
        if(!chain() || !h->reservedAndIdle() || !queue())
            return fail(Fault::Unprepared,"activation cancelled",kIOReturnNotReady);
        prior=Poll029::ns();
        report("requesting power");
        if(!choose056(slot))return fail(Fault::Unprepared,"host identity changed",kIOReturnNotReady);
        rc=h->requestWake();
        if(rc!=kIOReturnSuccess){
            h->finish(Fault::Wake,false);report("wake failed");return rc;
        }
        return kIOReturnSuccess;
    }
    static IOReturn activate(OSObject *client,void *option,void *,void *,void *){
        auto selected=reinterpret_cast<uintptr_t>(option);
        if(selected>2)return kIOReturnBadArgument;
        return static_cast<ASM4242PollControl *>(client)->once(unsigned(selected));
    }
    static IOReturn retire(OSObject *client,void *,void *,void *,void *){
        auto self=static_cast<ASM4242PollControl *>(client);
        self->stopping=true;
        if(self->timer)self->timer->cancelTimeout();
        if(self->waiting && self->gate)self->gate->commandWakeup(&self->waiting,true);
        if(self->h){
            self->h->queued=false;
            self->h->event(Trace035::Event::Detach);
            self->h->finish(Fault::Detached,false);
            self->h->identity=nullptr;
        }
        return kIOReturnSuccess;
    }
    void detachSources(){
        if(!wl)return;
        if(!stopping)wl->runAction(retire,this);
        if(timerAttached){wl->removeEventSource(timer);timerAttached=false;}
        if(gateAttached){wl->removeEventSource(gate);gateAttached=false;}
    }
public:
    bool start(IOService *controller) override {
        if(!Poll029::exact(controller,"IOThunderboltController",0x198))return false;
        auto nhi=controller->getProvider();
        if(!Poll029::exact(nhi,"AppleThunderboltNHI",Q::nhiSize))return false;
        auto hal=OSDynamicCast(ASM4242PollHAL,nhi->getProvider());
        if(!hal || !IOService::start(controller))return false;
        h=hal;h->retain();
        automatic078=h->getProperty("ASMAutoDual078")==kOSBooleanTrue;
        n=nhi;n->retain();
        c=controller;c->retain();
        wl=c->getWorkLoop();
        if(!wl)return false;
        wl->retain();
        gate=IOCommandGate::commandGate(this);
        timer=IOTimerEventSource::timerEventSource(this,fired);
        gateAttached=gate && wl->addEventSource(gate)==kIOReturnSuccess;
        timerAttached=gateAttached && timer && wl->addEventSource(timer)==kIOReturnSuccess;
        if(!timerAttached){detachSources();return false;}
        setProperty("ASMPollStage","waiting for standby checks");
        registerService(kIOServiceAsynchronous);
        if(timer->setTimeoutMS(2000)!=kIOReturnSuccess){
            detachSources();setProperty("ASMPollStage","standby timer unavailable");
        }
        return true;
    }
    IOReturn setProperties(OSObject *obj) override {
        if(IOUserClient::clientHasPrivilege(current_task(),kIOClientPrivilegeAdministrator)!=kIOReturnSuccess)
            return kIOReturnNotPrivileged;
        if(automatic078)return kIOReturnNotPermitted;
        auto d=OSDynamicCast(OSDictionary,obj);
        if(!d || d->getCount()!=1)return kIOReturnBadArgument;
        uintptr_t option=0;
        if(d->getObject("ASMHostOne040")==kOSBooleanTrue)option=1;
        else if(d->getObject("ASMHostTwo040")==kOSBooleanTrue)option=2;
        else if(d->getObject("ASMPollWake040")!=kOSBooleanTrue){
            if(!d->getObject("ASMInspectEnclosure040") && !d->getObject("ASMConnectEnclosure040") &&
               !d->getObject("ASMReconnectEnclosure040"))return kIOReturnBadArgument;
            return select061(d);
        }
        if(isInactive() || !gate || !wl || wl->onThread() || wl->inGate())return kIOReturnNotReady;
        return gate->runAction(activate,reinterpret_cast<void *>(option));
    }
    void stop(IOService *controller) override {detachSources();IOService::stop(controller);}
    void free() override {
        detachSources();
        OSSafeReleaseNULL(timer);OSSafeReleaseNULL(gate);OSSafeReleaseNULL(wl);
        OSSafeReleaseNULL(c);OSSafeReleaseNULL(n);OSSafeReleaseNULL(h);
        IOService::free();
    }
};
OSDefineMetaClassAndStructors(ASM4242PollControl,IOService)
