static void transitions(const char *root){
    using namespace HistoryTest;
    const unsigned before=checks;
    // The 0.3.2 trace: a timer fires after poweredStart and before
    // AppleThunderboltNHI reads the path count. The parent is still at 0.
    exercise([&](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.tick(9);q.h.earlyWake();
        pmCallback=[&](unsigned long n){
            if(n!=3)return;
            q.tick();
            assert(q.h.registerRead32(cap)==paths);
            assert(lastTimer->scheduled && q.pci.writes.size()==2);
            q.n.put(0xc0,uint8_t(1));q.n.put(0xc4,3U);q.n.put(0xcc,paths);q.n.put(0xd0,2U);
            q.n.put(0xb0,q.manager);q.n.put(0xb8,q.manager+1);
            q.on({0});q.on({paths});q.advance({0});q.advance({paths});
            q.tick(2);
            assert(!q.notified[0] && !q.notified[paths]);
        };
        q.h.setPowerState(3,&q.h);
        assert(!q.notified[0] && !q.notified[paths]);
        q.tick(2);
        assert(!q.notified[0] && !q.notified[paths]);
        q.pci.m->power=2;q.tick();
        assert(q.notified[0]==1 && q.notified[paths]==1);
        q.off({0});q.off({paths});q.h.setPowerState(0,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && q.fault()==Fault::None && q.number("ASMPCIVerified")==4);
        assert(!q.number("ASMPollRejected") && !q.number("ASMPCIRetained") && !lastTimer->scheduled);
        save(q.pci.m->events,root,"reentry");
    });
    // Replicate the measured PM0, earlyWake, PM3, current 0 -> 2 order.
    for(unsigned i=0;i<24;++i)exercise([&](Rack &q){
        q.arm();
        if(i!=1)q.h.setPowerState(i==2?1:0,i==3?static_cast<IOService *>(&q.controller):&q.h);
        q.pci.m->power=0;
        q.pci.desired=2;
        q.tick(9);
        if(i!=4)q.h.earlyWake();
        switch(i){
            case 5:q.h.earlyWake();break;
            case 6:q.pci.desired=0;break;
            case 7:q.pci.desired=1;break;
            case 8:q.pci.desired=3;break;
            case 9:q.pci.m->power=1;break;
            case 10:q.pci.m->power=3;break;
            case 11:q.pci.config[0x7c]=3;break;
            case 12:q.pci.config[0x78]=0;break;
            case 13:q.pci.config[4]=0x402;break;
            case 14:q.pci.config[6]=0;break;
            case 15:q.pci.config[16]+=0x40000;break;
            case 16:q.pci.config[0x8a]=0x20;break;
            case 17:q.pci.config[0x50]|=1<<16;break;
            case 18:q.pci.config[0x68]|=1U<<31;break;
            case 19:q.pci.owner=nullptr;break;
            case 20:q.h.setPowerState(0,&q.h);break;
            case 21:nowNS+=11000000000ULL;break;
            case 22:q.bridge[0].m->children.push_back(&q.pci);break;
        }
        q.h.setPowerState(3,i==23?static_cast<IOService *>(&q.controller):&q.h);
        q.pci.m->power=2;q.tick();
        if(!i){
            q.tick(6); // second publication is at firing 16, not at PM3
            assert(q.phase()==Phase::Live && q.h.m->publications==1 && changes.size()==1);
            assert((q.pci.writes==std::vector<unsigned>{0x402,0x406}));
            assert(!q.number("ASMPollFault") && !q.number("ASM035Gate") && q.number("ASMPollAccessible"));
            q.h.setPowerState(0,&q.h);q.tick();
            assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0x402,0}));
            save(q.pci.m->events,root,"transition");
        }else{
            assert(q.phase()==Phase::Ended && q.pci.writes.empty() && changes.empty() && !lastTimer->scheduled);
            assert(!q.number("ASMPollEntered") && !q.number("ASMPollAccessible") && !q.h.m->publications);
            if(i==4)save(q.pci.m->events,root,"noearly");
            if(i==6)save(q.pci.m->events,root,"wrongtarget");
        }
    });
    for(unsigned j=0;j<8;++j)exercise([&](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.h.earlyWake();
        q.pci.onWrite=[&](uint16_t v){
            if(v!=(j<4?0x402:0x406))return;
            switch(j%4){
                case 0:q.pci.desired=0;break;
                case 1:q.pci.config[0x7c]=3;break;
                case 2:q.h.earlyWake();break;
                case 3:q.h.setPowerState(1,&q.h);break;
            }
        };
        q.h.setPowerState(3,&q.h);q.pci.onWrite=nullptr;
        q.pci.m->power=2;q.tick();
        assert(q.phase()==Phase::Ended && changes.empty() && q.pci.writes.size()==(j<4?1U:2U));
        assert(!q.number("ASMPollAccessible") && q.number("ASMPCIRetained"));
    });
    exercise([](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.h.earlyWake();
        q.h.setPowerState(3,&q.h);q.tick(PM035::Transition::maxWaits);
        assert(lastTimer->scheduled && q.pci.writes.size()==2);
        q.tick();
        assert(q.phase()==Phase::Draining && q.fault()==Fault::DeadlinePM && q.number("ASMPCIRetained"));
        assert(q.number("ASMPollModeID")==unsigned(Mode::Drain) && q.pci.writes.size()==2);
        assert(!lastTimer->scheduled && !q.number("ASMPollTicks"));
    });
    exercise([](Rack &q){
        q.cold();q.h.earlyWake();
        assert(!q.ctl.setProperties(&q.d));
        q.h.setPowerState(0,&q.h);q.pci.m->power=0;
        q.h.setPowerState(3,&q.h);q.tick();
        assert(q.pci.writes.empty() && q.number("ASM035Gate")==unsigned(Gate::Parent));
    });
    // Successful PM while timers fire from a nested dispatch. There is
    // no config access, reporting, ownership lookup or ring notification
    // until PM has returned and the PCI state has been published.
    for(unsigned lag:{0U,1U,2U,8U,63U,64U})for(unsigned nested:{0U,1U,9U,150U})
    exercise([&](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.h.earlyWake();
        pmCallback=[&](unsigned long n){
            if(n!=3)return;
            auto reads=q.pci.reads;
            auto before=q.pci.m->events;
            const auto stats=q.ctl.m->counters;
            q.tick(nested);
            assert(q.pci.reads==reads && before==q.pci.m->events && stats==q.ctl.m->counters);
            assert(q.h.registerRead32(cap)==paths && lastTimer->scheduled);
        };
        q.h.setPowerState(3,&q.h);
        const auto reads=q.pci.reads;
        q.tick(lag);
        assert(lastTimer->scheduled && q.pci.reads==reads);
        q.pci.m->power=2;q.tick();
        assert(q.phase()==Phase::Live && q.fault()==Fault::None && q.pci.reads>reads);
        assert(q.number("ASM035Waits")==lag && q.number("ASM035Deferred")==nested);
        assert(q.number("ASMPollTicks")==1 && !q.number("ASM035Pending") && !q.number("ASM035TimerLost"));
        auto &items=q.pci.m->events;
        assert(occurrences(items,Event::Owner)==1 && occurrences(items,Event::ParentWait)==!!lag);
        q.h.setPowerState(0,&q.h);q.tick();
        assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0x402,0}));
        assert(q.number("ASMPCIVerified")==4 && !q.number("ASMPCIRetained"));
    });
    for(unsigned i=0;i<19;++i)exercise([&](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.h.earlyWake();
        pmCallback=[&](unsigned long n){
            if(n!=3)return;
            if(i==10)lastTimer->fail=true;
            q.tick();
            assert(q.h.registerRead32(cap)==paths);
            if(i==11)q.ctl.stop(&q.controller);
            if(i==12)q.h.setPowerState(0,&q.h);
            if(i==13)q.h.systemWillShutdown(1);
            if(i==14)q.h.lateSleep();
            if(i==15)q.h.setPowerState(3,&q.controller);
            if(i==16)q.h.setPowerState(3,&q.h);
            if(i==17){nowNS+=11000000000ULL;q.tick();assert(q.h.registerRead32(cap)==paths);}
        };
        q.h.setPowerState(3,&q.h);
        const auto reads=q.pci.reads;
        switch(i){
            case 0:q.pci.desired=1;break;
            case 1:q.pci.desired=0;break;
            case 2:q.pci.m->power=1;break;
            case 3:q.h.earlyWake();break;
            case 4:q.pci.owner=nullptr;break;
            case 5:q.pci.m->power=2;q.pci.config[4]=6;break;
            case 6:q.pci.m->power=2;q.at(imr+4)=1;break;
            case 7:q.pci.m->power=2;q.pci.config[16]+=0x40000;break;
            case 8:nowNS+=PM035::Transition::maxDelay;break;
            case 9:lastTimer->fail=true;break;
            case 18:q.pci.m->power=2;q.pci.config[0x7c]=3;break;
        }
        if(lastTimer->scheduled)q.tick();
        assert(!lastTimer->scheduled && q.pci.writes.size()==2);
        assert(!occurrences(q.pci.m->events,Event::Owner) && !q.number("ASMPollTicks"));
        if(i==11 || i==12 || i==13 || i==14){
            assert(occurrences(q.pci.m->events,Event::Finish));
            assert(!q.h.registerRead32(cap));
        }else if(i==10){
            assert(occurrences(q.pci.m->events,Event::Lost)==1);
            save(q.pci.m->events,root,"timerloss");
        }else if(i==6){
            assert(q.fault()==Fault::Mask && q.pci.reads>reads);
        }else if(i==8 || i==9 || i==17){
            assert(q.fault()==(i==9?Fault::Timer:Fault::DeadlinePM) && q.pci.reads==reads);
            assert(q.phase()==Phase::Draining && q.number("ASMPCIRetained"));
        }else{
            assert(q.fault()==Fault::Owner && q.phase()==Phase::Ended && q.number("ASMPCIRetained"));
            assert(q.pci.reads>reads || (i!=5 && i!=7 && i!=18));
        }
        assert(q.ctl.setProperties(&q.d)!=0 && q.pci.writes.size()==2);
    });
    // If the timer is unavailable or the publication expires while a
    // ring is active, Apple can still mask and disable it during shutdown.
    for(bool expired:{false,true})exercise([&](Rack &q){
        q.arm();q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.h.earlyWake();
        pmCallback=[&](unsigned long n){
            if(n!=3)return;
            q.on({0});q.advance({0});
            if(!expired)lastTimer->fail=true;
            q.tick();
            assert(!q.notified[0] && q.h.registerRead32(cap)==paths);
        };
        q.h.setPowerState(3,&q.h);
        if(expired){nowNS+=PM035::Transition::maxDelay;q.tick();}
        assert(!lastTimer->scheduled && !q.notified[0]);
        auto old=q.at(8);q.h.registerWrite32(8,1U<<16);assert(old==q.at(8));
        q.pci.m->power=2;q.off({0});q.h.lateSleep();
        assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0x402,0}));
        assert(!occurrences(q.pci.m->events,Event::Owner));
        if(expired)save(q.pci.m->events,root,"expired");
    });
    // Publication cannot be re-opened after the first successful timer.
    exercise([](Rack &q){
        q.wake();q.tick();
        assert(q.number("ASMPollTicks")==1);
        q.pci.m->power=0;q.tick(64);
        assert(q.phase()==Phase::Ended && q.fault()==Fault::Owner && !lastTimer->scheduled);
        assert(q.pci.writes.size()==2 && q.number("ASMPCIRetained") && !q.number("ASM035Waits"));
    });
    // All ordinal combinations, including invalid values. This component
    // makes no hardware calls and cannot authorize a later admission.
    for(unsigned a=0;a<256;++a)for(unsigned b=0;b<256;++b){
        PM035::Transition t;
        Power p;p.phase=Phase::Armed;p.initialOff=p.pmAttempt=p.wakeSent=true;
        t.arm();p.state(0);t.note(p,true);t.completed();p.state(3);t.note(p,true);
        bool accepted=t.open(p,a,b);
        assert(accepted==(b==2 && (a==0 || a==2)));
        if(accepted){
            assert(t.valid(p,a,b));assert(t.valid(p,2,2));assert(!t.valid(p,0,2));
            t.close();assert(!t.valid(p,0,2) && !t.open(p,a,b));
        }
    }
    printf("035: all 65536 current/target ordinal pairs and %u transition fixtures passed.\n",checks-before);
}
