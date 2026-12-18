// Same-tick changes happen inside a mock Apple manager callback. No real
// hardware is involved. Count actual manager entries separately from polls.
static void tests042(){
    using namespace FlowTest;
    const auto before=checks;
    for(Key key:{rx,tx})exercise([=](Rack &q){
        q.wake();q.tick();q.on(key);q.advance(key,3);
        auto normal=delivery;
        delivery=[&](void *,int hop,bool receive){
            assert(unsigned(hop)==key.hop() && receive==key.rx());
            ++q.notified[key.bit];
            q.mask(key,false);q.mask(key,true);
        };
        for(unsigned i=0;i<16;++i){
            next(q);
            assert(q.notified[key.bit]==(i<1?1:i<3?2:i<7?3:4));
        }
        delivery=normal;
        // New DMA with the same position may issue a fresh notification.
        q.off(key);q.on(key);q.advance(key,3);next(q);
        assert(q.notified[key.bit]==5 && !q.number("ASMPollInvalid"));
        q.off(key);
    });
    for(Key key:{tx,rx})exercise([=](Rack &q){
        q.wake();q.tick();pair(q);next(q);
        auto first=take(q);q.advance(key);
        auto normal=delivery;
        delivery=[&](void *m,int hop,bool receive){
            normal(m,hop,receive);q.off(key);q.on(key);
        };
        next(q);delivery=normal;
        auto b=take(q);
        assert((key.rx()?b.rx:b.tx).tick==0);
        assert((key.rx()?b.tx:b.rx).tick==b.tick);
        assert(!q.number("ASMPollInvalid") && !q.number("ASMPollWithdrawn"));
        if(!key.rx())assert(!q.ctl.m->txWait.at(1));
        next(q);
        auto c=take(q);
        const auto &renewed=key.rx()?c.rx:c.tx;
        assert(renewed.epoch>(key.rx()?first.rx:first.tx).epoch);
        assert(renewed.tick==c.tick && !renewed.deviceSteps && renewed.samples==1);
        q.off(rx);q.off(tx);
    });
    for(unsigned hop:{1U,8U,20U})exercise([=](Rack &q){
        q.wake();q.tick();
        const auto disabled=0x10000000U|(hop<<12);
        q.on(rx,enable|disabled);q.off(rx);
        for(auto v:{disabled,0U,disabled}){
            q.h.registerWrite32(rx.option(),v);
            assert(!q.at(rx.option()));
        }
        // A new raw mode ring cannot inherit the previous pair marker.
        q.on(rx,0xc0000000U);q.off(rx);
        q.h.registerWrite32(rx.option(),disabled);
        assert(q.at(rx.option())==disabled);
        next(q);
        assert(!q.number("ASMPollRejected") && !q.number("ASMPollInvalid"));
    });
    struct Readback {
        uint32_t residue=0,writes=0;
        void write(unsigned o,uint32_t v){assert(o==rx.option() && v==0);++writes;}
        uint32_t read(unsigned o){assert(o==rx.option());return residue;}
    };
    for(unsigned stuck:{0x8000U,0x10000000U,enable,~0U}){
        Readback dev{};
        Access io{};
        assert(io.begin(9,control|rx.flag()));
        auto &ch=io.ch[rx.bit];
        ch.options=0x90008000;ch.stage=3;ch.epoch=7;
        assert(io.write(dev,rx.option(),0x10008000) && io.quiescent());
        dev.residue=stuck;
        assert(!io.write(dev,rx.option(),0x10008000));
        assert(!io.quiescent() && !io.write(dev,rx.desc(),0x1000));
        assert(!io.write(dev,rx.option(),0x10002000));
        io.drain();assert(!io.close() && dev.writes==2);
        dev.residue=0;
        assert(io.write(dev,rx.option(),0) && io.quiescent() && io.close());
    }
    exercise([](Rack &q){
        q.wake();q.tick();q.on(tx,0x90000000);q.on(rx,0x90008000);
        q.advance(tx,4095);next(q);next(q);
        // Cross the end and advance again. Match the observed single-packet
        // wait at slot 4 without assuming what the descriptors contain.
        for(unsigned n:{1U,3U}){
            post(q,tx,n,n);q.advance(tx,n);next(q);next(q);
            assert(!q.ctl.m->txWait.at(1));
        }
        post(q,tx,4,4);post(q,tx,5,5);q.advance(tx,4);next(q);
        auto first=take(q);
        const auto early=q.ctl.m->txWait;
        assert(first.tx.waiting==1 && first.tx.device.since==first.ns);
        assert((early==std::vector<uint64_t>{first.tick,first.tx.epoch,first.ns,4,5,4,2}));
        post(q,tx,41,41);q.advance(rx,20);next(q);
        auto final=take(q);
        auto end=q.ctl.m->txWait;
        assert(final.tx.waiting==37 && !final.tx.done && !final.tx.unposted);
        assert(end[0]==final.tick && std::equal(early.begin()+1,early.end(),end.begin()+1));
        q.advance(tx,41);next(q);
        auto recovered=take(q);
        assert((q.ctl.m->txWait==std::vector<uint64_t>{recovered.tick,0,0,0,0,0,0}));
        q.off(tx);next(q);assert(!q.ctl.m->txWait.at(1));
        q.on(tx,0x90000000);next(q);
        assert(q.ctl.m->txWait.at(6)==1 && !q.ctl.m->txWait.at(5));
        q.off(tx);q.off(rx);
    });
    exercise([](Rack &q){
        // Reproduce the non-aggregated cursor sequence. Only the mock
        // chooses when consumption stops and when it resumes.
        q.wake();q.tick();q.on(tx,0x90000000);q.on(rx,0x90008000);
        next(q);q.advance(tx,4095);next(q);next(q);
        for(unsigned n:{0U,1U,2U,3U}){
            post(q,tx,n,n);q.advance(tx,n);next(q);next(q);
            const auto t=take(q).tx;
            assert(t.deviceSteps==4096+n && t.retiredSteps==t.deviceSteps);
            assert(!t.waiting && !t.done && !t.unposted);
        }
        const auto calls=q.notified[tx.bit];
        post(q,tx,4,4);next(q);
        const auto onset=take(q);
        const auto frozen=q.ctl.m->txWait;
        assert((frozen==std::vector<uint64_t>{onset.tick,onset.tx.epoch,onset.ns,3,4,3,2}));
        assert(onset.tx.room==4094 && onset.tx.waiting==1);
        for(unsigned n:{5U,6U,13U}){
            post(q,tx,n,n);next(q);
            const auto t=take(q).tx;
            assert(t.deviceSteps==4099 && t.retiredSteps==4099 && t.waiting==n-3);
            assert(!t.done && !t.unposted && t.device.since==onset.ns);
            assert(std::equal(frozen.begin()+1,frozen.end(),q.ctl.m->txWait.begin()+1));
            assert(q.notified[tx.bit]==calls && !q.number("ASMPollInvalid"));
        }
        q.advance(tx,13);next(q);next(q);
        const auto recovered=take(q).tx;
        assert(recovered.retiredSteps==4109 && !recovered.waiting && !q.ctl.m->txWait.at(1));
        q.off(tx);q.off(rx);
    });
    printf("042: %u mock IP cases covering duplicate stop, epoch changes, notification limits and TX wait onset.\n",checks-before);
}
