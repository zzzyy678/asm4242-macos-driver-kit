// Dedicated IP RX has no readable software cursor in Rack. Count calls to
// the mock manager independently of attempts to look it up.
static void tests041(){
    using namespace FlowTest;
    const auto before=checks;
    exercise([](Rack &q){
        q.wake();q.tick();q.on(rx);
        auto &name=q.ring[rx.bit].m->name;
        const auto valid=name;
        for(unsigned n=0;n<2;++n){
            // A success on the previous index cannot acknowledge this one.
            q.advance(rx,4+4*n);
            name="unrelated";next(q);
            assert(q.number("ASMPollWithdrawn")==n+1 && !q.number("ASMPollInvalid"));
            assert(q.notified[rx.bit]==int(n));
            name=valid;
            post(q,rx,2*n);next(q);
            assert(q.notified[rx.bit]==int(n+1) && q.number("ASMPollRxIP")==n+1);
            // After actual dispatch a fresh post ends speculative retries.
            post(q,rx,2*n+1);q.tick(16);next(q);
            assert(q.notified[rx.bit]==int(n+1) && q.number("ASMPollWithdrawn")==n+1);
        }
        q.off(rx);
    });
    exercise([](Rack &q){
        q.wake();q.tick();q.on(rx);q.advance(rx,16);
        auto &name=q.ring[rx.bit].m->name;
        const auto valid=name;
        name="unrelated";
        // Fresh posts cannot erase a failed attempt or reset its backoff.
        for(unsigned t=0;t<16;++t){
            if(t)post(q,rx,t-1);
            next(q);
            const unsigned attempts=t<1?1:t<3?2:t<7?3:4;
            assert(q.number("ASMPollWithdrawn")==attempts && !q.notified[rx.bit]);
        }
        name=valid;post(q,rx,15);q.tick(64);next(q);
        assert(q.number("ASMPollWithdrawn")==4 && !q.number("ASMPollRxIP"));
        assert(!q.number("ASMPollInvalid") && !q.number("ASMPollStalled"));
        q.advance(rx,17);next(q);
        assert(q.notified[rx.bit]==1 && q.number("ASMPollRxIP")==1);
        q.off(rx);
    });
    exercise([](Rack &q){
        q.wake();q.tick();q.on(rx);q.advance(rx,3);
        auto &name=q.ring[rx.bit].m->name;
        const auto valid=name;
        name="unrelated";next(q);
        const auto first=take(q).rx.epoch;
        assert(first && q.number("ASMPollWithdrawn")==1);
        q.off(rx);q.on(rx);name=valid;next(q);
        assert(take(q).rx.epoch>first && !q.notified[rx.bit]);
        q.advance(rx,3);next(q);
        assert(q.notified[rx.bit]==1);
        q.off(rx);q.on(rx);q.advance(rx,3);next(q);
        assert(q.notified[rx.bit]==2 && !q.number("ASMPollInvalid"));
        q.off(rx);
    });
    exercise([](Rack &q){
        q.wake();q.tick();pair(q);q.advance(tx);q.advance(rx);
        const auto normal=delivery;
        delivery=[&q,normal](void *manager,int hop,bool receive){
            assert(!receive && unsigned(hop)==tx.hop());
            normal(manager,hop,receive);
            q.off(rx); // Selected at poll entry, removed before RX sampling.
        };
        next(q);delivery=normal;
        assert(q.notified[tx.bit]==1 && !q.notified[rx.bit]);
        assert(q.number("ASMPollWithdrawn")==1 && !q.number("ASMPollInvalid"));
        assert(!take(q).rx.tick && q.number("ASMPollImages")==1);
        q.on(rx);q.advance(rx);next(q);
        assert(q.notified[rx.bit]==1 && q.number("ASMPollWithdrawn")==1);
        assert(!q.number("ASMPollInvalid") && !q.number("ASMPollRejected"));
        q.off(tx);q.off(rx);
    });
    exercise([](Rack &q){
        q.wake();q.tick();q.on(rx);
        q.advance(rx,4096); // Still subscribed, hardware index outside ring.
        next(q);
        assert(q.number("ASMPollInvalid")==1 && !q.number("ASMPollWithdrawn"));
        assert(q.number("ASMPollBadBit")==rx.bit && q.number("ASMPollReason")==1);
        assert(!q.notified[rx.bit] && !take(q).rx.tick);
        q.off(rx);
    });
    for(unsigned hop:{2U,8U,20U})exercise([=](Rack &q){
        q.wake();q.tick();
        const unsigned flags=0x90000000U|(hop<<12);
        q.on(tx,0x90000000U);
        for(unsigned n=0;n<2;++n){
            q.on(rx,flags);q.advance(rx,1);next(q);
            assert(take(q).rx.options==flags && take(q).rx.asked==flags);
            assert(q.notified[rx.bit]==int(n+1));
            const auto desc=q.at(rx.desc()), pdf=q.at(rx.option()+4);
            q.off(rx);
            assert(!q.at(rx.option()) && q.at(tx.option())==0x90000000U);
            assert(q.at(rx.desc())==desc && q.at(rx.option()+4)==pdf);
        }
        q.off(tx);next(q);
        assert(q.at(tx.option())==0x10000000U && !q.number("ASMPollRejected"));
        assert(!q.number("ASMPollInvalid") && !q.number("ASMPollRunning"));
    });
    exercise([](Rack &q){
        q.wake();q.tick();
        for(unsigned flags:{0xc0000000U,0xd0008000U,0x90015000U,0xb0008000U}){
            q.on(rx,flags);q.off(rx);
            assert(q.at(rx.option())==(flags&~enable));
        }
        const Key controlRx{paths};
        q.on(controlRx,0x90008000U);q.off(controlRx);
        assert(q.at(controlRx.option())==0x10008000U);
    });
    // A stale pair after disable must not allow a premature PCI handback.
    struct Sticky {
        uint32_t residue=0,last=~0U,writes=0,reads=0;
        void write(unsigned offset,uint32_t value){
            assert(offset==rx.option());last=value;++writes;
        }
        uint32_t read(unsigned offset){assert(offset==rx.option());++reads;return residue;}
    };
    for(unsigned residue:{0U,0x8000U,0x10000000U,enable,~0U}){
        Access io{};
        assert(io.begin(1,control|rx.flag()));
        auto &r=io.ch[rx.bit];r.options=0x90008000;r.stage=3;r.epoch=7;
        io.drain();
        Sticky bar{residue};
        assert(!io.write(bar,rx.option(),0x7fffffff) && !bar.writes && !bar.reads);
        assert(io.write(bar,rx.option(),0x10008000)==!residue);
        assert(bar.writes==1 && bar.reads==1 && bar.last==0);
        assert(r.epoch==(residue?7U:8U) && io.quiescent()==!residue && io.close()==!residue);
        assert(io.record.rejected==(residue?2U:1U));
    }
    printf("041: %u mock IP ring cases covering dispatch, withdrawal, invalid samples and RX shutdown.\n",checks-before);
}
