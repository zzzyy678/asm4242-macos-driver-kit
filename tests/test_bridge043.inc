static void tests043(){
    using namespace FlowTest;
    const auto before=checks;
    struct Device {
        uint32_t control=0,index=0;
        std::vector<unsigned> events;
        void write(unsigned o,unsigned v){
            assert(!v && (o==rx.option() || o==rx.desc()+8));
            events.push_back(o);
        }
        uint32_t read(unsigned o){
            assert(o==rx.option() || o==rx.desc()+8);
            events.push_back(o|1);
            return o==rx.option()?control:index;
        }
    };
    for(auto cp:{0U,1U,0xfff0000U,0x10000000U,~0U}){
        Access io{};
        assert(io.begin(1,control|rx.flag()));
        auto &c=io.ch[rx.bit];
        c.low=0x1000;c.size=4096;c.options=0x90008000;c.stage=3;c.published=17;
        Device dev{};
        dev.control=enable;
        assert(!io.write(dev,rx.option(),0) && dev.events.size()==2);
        dev.control=0;dev.index=cp;
        io.drain();
        bool good=cp==0 || cp==0xfff0000U;
        assert(io.write(dev,rx.option(),0x10008000U)==good);
        assert((dev.events==std::vector<unsigned>{rx.option(),rx.option()+1,
            rx.option(),rx.option()+1,rx.desc()+8,rx.desc()+9}));
        assert(io.quiescent()==good && io.record.resetFailures==!good);
        if(!good){
            assert(c.published==17 && c.clearPending && !io.close());
            dev.index=0;
            assert(io.write(dev,rx.option(),0));
        }
        assert(!c.published && !c.clearPending && io.record.resets==1);
        assert(io.write(dev,rx.option(),0) && io.record.resets==1 && io.close());
    }
    for(bool reverse:{false,true})exercise([=](Rack &q){
        q.wake();q.tick();
        if(reverse)q.on(rx,0x90008000);
        q.on(tx,0x90000000);
        if(!reverse)q.on(rx,0x90008000);
        next(q);
        auto a=q.ctl.m->rings043;
        assert(a.size()==21 && a[0]==take(q).tick && a[1]==2 && !a[2] && !a[3]);
        assert(a[4]==1 && a[5]==4095 && !a[6]);
        assert(a[7]==(reverse?2:1) && a[14]==(reverse?1:2));
        assert(a[8]==tx.hop() && a[15]==rx.hop() && a[9] && a[16]);
        assert(a[10]==a[11] && a[11]==0x90000000 && a[17]==a[18] && a[18]==0x90008000);
        assert(!a[12] && !a[13] && !a[19] && a[20]==~0U);
        q.advance(tx,4095);next(q);next(q);
        post(q,tx,0,0);post(q,tx,0,0);post(q,tx,2,2);
        q.off(rx);q.off(tx);next(q);
        auto b=q.ctl.m->rings043;
        assert(b[2]==1 && !b[3] && b[4]==4 && b[5]==4098 && b[6]==1);
        assert(std::equal(a.begin()+7,a.end(),b.begin()+7));
        assert(!q.at(rx.desc()+8));
        q.on(tx,0x90000000);next(q);
        auto c=q.ctl.m->rings043;
        assert(c[1]==3 && c[7]==3 && c[9]>a[9] && c[4]==1 && c[5]==4095 && !c[6]);
        q.off(tx);
    });
    printf("043: %u start order and reconnect fixtures plus RX disable and index readback faults.\n",checks-before);
}
