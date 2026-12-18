namespace FlowTest {
using Flow034::Snapshot;
constexpr Key tx{8},rx{29};
static Snapshot take(Rack &q,const char *root=nullptr,const char *name=nullptr){
    const auto &v=q.ctl.m->flow;
    Snapshot out;
    assert(v.size()*8==sizeof(out));
    std::memcpy(&out,v.data(),sizeof(out));
    assert(out.version==0x03400001 && out.tick==q.number("ASMPollTicks") && out.ns==nowNS);
    if(root && name){
        const auto file=std::string(root)+"/flow-"+name+".bin";
        auto f=std::fopen(file.c_str(),"wbx");
        assert(f && fwrite(v.data(),8,v.size(),f)==v.size() && !fclose(f));
    }
    return out;
}
static void next(Rack &q){nowNS+=1000000000ULL;q.tick();}
static void post(Rack &q,Key k,unsigned value,unsigned prepared=0){
    unsigned hw=k.device(q.at(k.desc()+8));
    q.h.registerWrite32(k.desc()+8,k.rx()?value:value<<16);
    q.advance(k,hw); // Simulate the read-only half of the register.
    if(!k.rx()){q.ring[k.bit].put(0x50,value);q.ring[k.bit].put(0x48,prepared);}
}
static void pair(Rack &q){q.on(tx);q.on(rx);}
}
static void flowIntegration(const char *root){
    using namespace FlowTest;
    exercise([&](Rack &q){
        q.wake();assert(q.ctl.m->flow.empty());
        q.on({0});q.on({paths});q.tick();
        auto idle=take(q,root,"control");
        assert(idle.selected==control && !idle.tx.tick && !idle.rx.tick);
        pair(q);q.tick(15);
        auto a=take(q,root,"waiting");
        assert(a.selected==0x20200101 && a.tx.tick==a.tick && a.rx.tick==a.tick && !a.multiple && !a.skipped);
        assert(a.tx.samples==15 && a.tx.waiting==4095 && !a.tx.done && a.tx.device.longest==14000000);
        assert(!q.number("ASMPollStalled") && !q.notified[8] && !q.notified[29]);
        q.advance(tx,4095);q.advance(rx,4095);
        next(q);auto b=take(q,root,"exhausted");
        assert(!b.rx.room && b.rx.prepare.since==b.ns && b.tx.done==4095 && !b.tx.waiting);
        assert(q.notified[8]==1 && q.notified[29]==1);
        q.tick(1000);
        auto c=take(q,root,"retired");
        assert(c.tx.retired==4095 && c.tx.room==4095 && c.tx.retiredSteps==4095 && !c.tx.done);
        assert(c.rx.prepare.longest==1000000000 && q.notified[29]==4 && !q.number("ASMPollStalled"));
        post(q,tx,3,5);post(q,rx,4);
        q.advance(tx,2);q.advance(rx,1);
        next(q);auto d=take(q,root,"wrap");
        assert(d.tx.postSteps==4 && d.tx.deviceSteps==4098 && d.tx.deviceWraps==1 && d.tx.postWraps==1);
        assert(d.rx.room==3 && d.rx.deviceWraps==1 && d.rx.postWraps==1 && !d.rx.prepare.since);
        assert(d.tx.done==3 && d.tx.waiting==1 && d.tx.unposted==2 && d.tx.room==4089);
        next(q);auto e=take(q,root,"unposted");
        assert(e.tx.retiredWraps==1 && e.tx.retiredSteps==4098 && e.tx.retired==2 && !e.tx.done);
        assert(e.tx.prepare.longest>=1000000000 && e.tx.device.longest>=1000000000);
        assert(!q.number("ASMPollStalled") && !q.number("ASMPollInvalid"));
        q.off(tx);q.off(rx);next(q);auto f=take(q,root,"detached");
        assert(f.selected==control && f.tx.tick==e.tick && f.rx.tick==e.tick);
        pair(q);next(q);auto g=take(q,root,"reconnect");
        assert(g.tx.epoch>e.tx.epoch && g.rx.epoch>e.rx.epoch && g.tx.hop==8 && g.rx.hop==8);
        assert(g.tx.samples==1 && g.rx.samples==1 && !g.tx.deviceSteps && !g.rx.deviceSteps);
        assert(!g.tx.prepare.longest && !g.tx.device.longest && !g.rx.prepare.longest);
        q.on({20});next(q);auto multi=take(q,root,"multi");
        assert(multi.multiple==1 && multi.skipped==2 && multi.tx.tick==g.tick && multi.rx.tick==multi.tick);
        q.off({20});q.off(tx);q.off(rx);q.off({0});q.off({paths});
        assert(q.fault()==Fault::None && !q.number("ASMPollRejected") && !q.number("ASMPollPhysicalMask"));
    });
    exercise([&](Rack &q){
        q.wake();pair(q);q.advance(tx,7);
        delivery=[&](void *,int i,bool r){assert(!r && i==8);++q.notified[8];};
        q.tick(16);const auto s=take(q,root,"software");
        assert(s.tx.software.longest==15000000 && s.tx.done==7 && !s.tx.retired && s.tx.waiting==4088);
        assert(q.number("ASMPollStalled") && q.notified[8]==4 && !q.number("ASMPollInvalid"));
        q.off(tx);q.off(rx);
    });
    exercise([&](Rack &q){
        q.wake();pair(q);q.tick();
        auto a=take(q);
        q.ctl.m->loseFlow=true;q.advance(tx,4);q.advance(rx,8);
        next(q);assert(q.number("ASM034FlowLost")==1 && q.ctl.m->flow.at(1)==a.tick);
        assert(q.notified[8]==1 && q.notified[29]==1 && q.fault()==Fault::None);
        q.ctl.m->loseFlow=false;next(q);
        assert(take(q).tx.retired==4 && q.number("ASM034FlowLost")==1);
        q.off(tx);q.off(rx);
    });
    exercise([&](Rack &q){
        q.wake();pair(q);q.tick();
        auto a=take(q);
        q.at(tx.desc()+8)|=0x1000;
        q.at(rx.desc()+8)|=0x10000000;
        next(q);auto b=take(q,root,"invalid");
        assert(b.tx.tick==a.tick && b.rx.tick==a.tick && q.number("ASMPollInvalid")==2);
        assert(!q.notified[8] && !q.notified[29]);q.off(tx);q.off(rx);
    });
}
