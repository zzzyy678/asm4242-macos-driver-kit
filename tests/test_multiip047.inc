// Two independent network clients, not two simultaneous host sockets.
// The fixture models the Apple ring callbacks, not actual cable traffic.
namespace NetworkTest047 {
static Flow047::Snapshot take(Rack &q){
    const auto &buf=q.ctl.m->flows047;
    Flow047::Snapshot s;
    assert(buf.size()*8==sizeof(s));
    std::memcpy(&s,buf.data(),sizeof(s));
    assert(s.version==0x04700001 && s.tick==q.number("ASMPollTicks") && s.ns==nowNS);
    return s;
}
static Flow034::Point point(const Flow047::Snapshot &s,Key key){
    auto *p=key.rx()?s.rx:s.tx;
    assert(s.current&key.flag());
    for(unsigned i=0;i<2;++i)if(p[i].hop==key.hop() && p[i].tick==s.tick)return p[i];
    assert(false);
    return {};
}
struct Path {
    Key tx,rx;
    uint64_t bits()const{return tx.flag()|rx.flag();}
    void start(Rack &q,unsigned target)const{
        q.on(tx,target?0x90000000U:0x80000000U);
        q.on(rx,target?(0x90000000U|(target<<12)):0x80000000U);
    }
    void stop(Rack &q)const{q.off(rx);q.off(tx);}
};
}
static void testsMultiIP047(const char *dir){
    auto emit=[&](const Flow047::Snapshot &snap,const char *name){
        if(!dir)return;
        auto f=std::fopen((std::string(dir)+"/"+name).c_str(),"wbx");
        assert(f && fwrite(&snap,sizeof(snap),1,f)==1 && !fclose(f));
    };
    using namespace NetworkTest047;
    using FlowTest::next;
    using FlowTest::post;
    const unsigned previous=checks;
    // All transmit and receive indexes, asymmetric RX/TX, both detach
    // orders, E2E and non-E2E, and reuse of the same hop on reconnect.
    for(unsigned n=1;n<paths;++n)for(bool newer:{false,true})for(bool e2e:{true,false})exercise([&](Rack &q){
        q.wake();q.tick();q.on({0});q.on({paths});
        const Path first{{n},{paths+1+(n+7)%20}},second{{1+n%20},{paths+1+(n+8)%20}};
        const auto &leaving=newer?second:first,&stay=newer?first:second;
        first.start(q,e2e?n:0);next(q);
        second.start(q,e2e?second.tx.hop():0);next(q);
        const auto both=take(q);
        assert(!both.invalid && !both.overflow && both.current==(first.bits()|second.bits()));
        assert(both.paired==(e2e?both.current:0));
        const auto legacy=FlowTest::take(q);
        assert(legacy.multiple && legacy.skipped && legacy.tx.tick<legacy.tick && legacy.rx.tick<legacy.tick);
        auto before=q.number("ASMPollWrites");
        for(auto k:{first.tx,first.rx,second.tx,second.rx,Key{0},Key{paths}})q.advance(k,1);
        next(q);
        auto active=take(q);
        assert(q.number("ASMPollWrites")==before);
        for(auto k:{first.tx,first.rx,second.tx,second.rx,Key{0},Key{paths}}){
            assert(q.notified[k.bit]==1);
            if(k.hop())assert(point(active,k).deviceSteps==1);
        }
        assert(!point(active,first.tx).done && !point(active,second.tx).done);
        // No TX movement on one path cannot stop the other.
        q.advance(stay.tx,4095);q.advance(stay.rx,3);next(q);
        const auto moved=take(q);
        if(n==3 && e2e && newer){emit(active,"dual-a.bin");emit(moved,"dual-b.bin");}
        assert(point(moved,leaving.tx).waiting==4094 && point(moved,leaving.tx).device.since);
        assert(!point(moved,stay.tx).waiting && point(moved,stay.tx).room==4095);
        assert(q.notified[leaving.tx.bit]==1 && q.notified[stay.tx.bit]==2);
        leaving.stop(q);
        post(q,stay.tx,2,2);q.advance(stay.tx,2);q.advance(stay.rx,4);next(q);
        const auto one=take(q);
        assert(one.current==stay.bits() && !one.invalid && !one.overflow);
        assert(one.paired==(e2e?stay.bits():0));
        assert(point(one,stay.tx).deviceSteps==4098 && point(one,stay.tx).deviceWraps==1);
        assert(point(one,stay.rx).deviceSteps==4 && q.notified[stay.tx.bit]==3);
        leaving.start(q,e2e?leaving.tx.hop():0);
        q.advance(leaving.tx,1);q.advance(leaving.rx,1);
        post(q,stay.tx,6,6);q.advance(stay.tx,6);next(q);
        const auto back=take(q);
        assert(!back.invalid && !back.overflow && back.current==both.current);
        assert(point(back,stay.tx).deviceSteps==4102 && !point(back,stay.tx).waiting);
        for(auto k:{leaving.tx,leaving.rx}){
            auto f=point(back,k);
            assert(f.epoch!=point(both,k).epoch && f.samples==1 && !f.deviceSteps && !f.deviceWraps);
        }
        for(auto k:{stay.tx,stay.rx})assert(point(back,k).epoch==point(both,k).epoch);
        assert(!q.number("ASMPollInvalid") && !q.number("ASMPollRejected") && !q.number("ASMPollStalled"));
        leaving.stop(q);stay.stop(q);q.off({0});q.off({paths});
        next(q);assert(!take(q).current && !take(q).paired);
    });
    for(unsigned kind=0;kind<6;++kind)exercise([&](Rack &q){
        q.wake();q.tick();
        const Path a{{2},{paths+3}},b{{4},{paths+5}};
        a.start(q,2);b.start(q,kind==0?2:4);
        next(q);const auto x=take(q);
        if(kind==0)assert(!x.paired && x.current==(a.bits()|b.bits()));
        if(kind==1){
            q.on({20});q.advance({20});next(q);
            auto snap=take(q);
            const auto excess=a.tx.flag()|b.tx.flag()|Key{20}.flag();
            assert(snap.overflow==excess && !snap.paired && snap.invalid==excess && q.notified[20]==1);
            q.off({20});next(q);assert(take(q).paired==x.paired);
        }
        if(kind==2 || kind==3){
            const auto old=delivery;
            const Key drop=kind==2?a.tx:a.rx;
            delivery=[&](void *m,int i,bool rx){
                old(m,i,rx);
                if(i==int(drop.hop()) && rx==drop.rx()){
                    q.mask(drop,false);q.mask(drop,true);
                }
            };
            q.advance(drop);q.advance(b.tx);next(q);
            const auto snap=take(q);
            assert((snap.current&drop.flag())==0 && snap.invalid==drop.flag() && !snap.paired);
            assert(point(snap,b.tx).deviceSteps==1);
            delivery=old;
            next(q);assert(point(take(q),drop).epoch!=point(x,drop).epoch);
        }
        if(kind==4){
            q.ctl.m->loseFlows047=true;
            q.advance(a.tx);q.advance(b.tx);next(q);
            assert(q.ctl.m->flows047.at(1)==x.tick && q.number("ASM047FlowsLost")==1);
            assert(q.notified[a.tx.bit]==1 && q.notified[b.tx.bit]==1);
            q.ctl.m->loseFlows047=false;next(q);assert(take(q).current==x.current);
        }
        if(kind==5){
            q.mask(a.rx,false);next(q);auto snap=take(q);
            assert(!(snap.current&a.rx.flag()) && snap.paired==b.bits());
            q.mask(a.rx,true);next(q);assert(take(q).paired==x.paired);
        }
        a.stop(q);b.stop(q);
    });
    printf("047: %u independent IP queue scenarios, callback mutation, reused hops, partial detach and overflow.\n",checks-previous);
}
