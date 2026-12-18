namespace HistoryTest {
using Trace035::Event;
using Trace035::Gate;
constexpr unsigned width=Trace035::Trace::width;
constexpr unsigned limit=Trace035::Trace::limit;
using Words=std::vector<uint32_t>;
static unsigned occurrences(const Words &w,Event e){
    unsigned n=0;
    for(unsigned j=0;j<w.size();j+=width)n+=(w[j]&255)==unsigned(e);
    return n;
}
static void save(const Words &w,const char *root,const char *name){
    assert(!w.empty() && !(w.size()%width) && w.size()<=width*limit);
    uint64_t previous=0;
    for(unsigned j=0;j<w.size();j+=width){
        assert((w[j]&~255U)==(0x03500000|((j/width)<<8)));
        uint64_t instant=w[j+1]|(uint64_t(w[j+2])<<32);
        assert(instant>=previous);previous=instant;
    }
    if(root){
        const std::string file=std::string(root)+"/"+name+".bin";
        auto fp=std::fopen(file.c_str(),"wbx");
        assert(fp && fwrite(w.data(),4,w.size(),fp)==w.size() && !fclose(fp));
    }
}
}
static void history(const char *root){
    using namespace HistoryTest;
    // The power cycle must not carry a PCI command change or touch the BAR.
    for(unsigned level:{0,1,2})exercise([&](Rack &q){
        q.arm();
        const auto before=q.pci.config;
        q.pci.m->power=0;
        for(auto &x:q.pci.config)x.second=~0U;
        q.h.setPowerState(level,&q.h);
        q.tick(4);
        assert(q.phase()==Phase::Armed && !q.number("ASMPollAccessible") && q.pci.writes.empty());
        assert(!q.number("ASMPollReads") && !q.number("ASMPollWrites") && changes.empty());
        q.pci.config=before;q.pci.m->power=2;
        pmCallback=[&](unsigned long n){
            if(n!=3)return;
            assert(q.pci.config[4]==0x406 && q.h.registerRead32(cap)==paths);
            q.n.put(0xc0,uint8_t(1));q.n.put(0xc4,3U);q.n.put(0xcc,paths);q.n.put(0xd0,2U);
            q.n.put(0xb0,q.manager);q.n.put(0xb8,q.manager+1);
        };
        q.h.setPowerState(3,&q.h);q.tick(125);
        assert(q.phase()==Phase::Live && !q.number("ASM035Gate") && changes.size()==1);
        assert((q.pci.writes==std::vector<unsigned>{0x402,0x406}));
        q.h.setPowerState(3,&q.h);q.tick();
        assert(changes.size()==1 && q.pci.writes.size()==2 && q.h.m->publications==1);
        q.h.setPowerState(0,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && !q.number("ASMPollAccessible") && !lastTimer->scheduled);
        assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0x402,0}));
        q.ctl.stop(&q.controller);
        q.n.m->inactive=true;q.controller.m->inactive=true;q.h.m->inactive=true;
        const auto &w=q.pci.m->events;
        assert(occurrences(w,Event::Bound)==1 && occurrences(w,Event::Requested)==1 &&
               occurrences(w,Event::Powered)==1 && occurrences(w,Event::Detach)==1 &&
               occurrences(w,Event::BeforeApple)==2 && occurrences(w,Event::AfterApple)==2);
        if(!level)save(w,root,"cycle");
    });
    for(unsigned i=0;i<11;++i)exercise([&](Rack &q){
        q.arm();
        switch(i){
            case 0:q.pci.m->power=0;break;
            case 1:q.pci.config[0]=~0U;break;
            case 2:q.pci.config[4]=0x402;break;
            case 3:q.pci.config[4]=0x406;break;
            case 4:q.pci.config[4]=0xffff;break;
            case 5:q.pci.config[16]+=0x40000;break;
            case 6:q.pci.config[0x7c]|=3;break;
            case 7:q.mem.offset=4096;break;
            case 8:nowNS+=10000000000ULL;break;
            case 9:q.p[0].config[0x9a]=8;break;
            case 10:q.pci.config[0x68]|=0x80000000;break;
        }
        auto cmd=q.pci.config[4];
        q.h.setPowerState(3,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && q.pci.writes.empty() && q.pci.config[4]==cmd &&
               !q.number("ASMPollWrites") && !q.number("ASMPollAccessible") && !lastTimer->scheduled);
        q.pci.m->power=2;q.pci.config[4]=0;
        assert(!q.h.setPowerState(3,&q.h) && changes.empty() && q.pci.writes.empty());
        assert(q.ctl.setProperties(&q.d)!=0);
        q.ctl.stop(&q.controller);
        const auto &w=q.pci.m->events;
        assert(occurrences(w,Event::Deny)==1 && occurrences(w,Event::BeforeApple)==0 &&
               occurrences(w,Event::Finish)>=1 && occurrences(w,Event::Detach)==1);
        if(i==2){assert(q.number("ASM035Gate")==unsigned(Gate::Nonzero));save(w,root,"nonzero");}
        if(i==8){assert(q.number("ASM035Gate")==unsigned(Gate::Deadline));save(w,root,"timeout");}
    });
    for(unsigned n:{0,1,2,3,4})exercise([&](Rack &q){
        q.cold();
        duringRegister=[&](){
            assert(!held && q.wl.inGate() && q.pci.writes.empty());
            q.h.setPowerState(n,&q.h);
            assert(q.pci.writes.empty() && changes.empty() && !q.h.m->publications);
        };
        assert(!q.ctl.setProperties(&q.d) && q.pci.writes.empty());
        q.h.setPowerState(3,&q.h);q.tick();
        if(n<3){
            assert(q.phase()==Phase::Live && changes.size()==1);
            q.h.setPowerState(1,&q.h);q.tick();
        }else{
            assert(q.phase()==Phase::Ended && q.pci.writes.empty() && changes.empty() &&
                   q.number("ASM035Gate")==unsigned(Gate::Parent));
        }
    });
    exercise([&](Rack &q){
        q.arm();
        for(unsigned j=0;j<160;++j)q.h.setPowerState(0,&q.h);
        const auto copy=q.pci.m->events;
        assert(copy.size()==limit*width && q.pci.writes.empty());
        nowNS+=11000000000ULL;q.tick();
        q.h.setPowerState(3,&q.h);q.ctl.stop(&q.controller);
        assert(copy==q.pci.m->events && q.pci.writes.empty() && !lastTimer->scheduled);
        save(copy,root,"limit");
    });
    exercise([&](Rack &q){
        q.arm();
        q.h.setPowerState(3,&q.h);
        q.ctl.stop(&q.controller);
        auto &w=q.pci.m->events;
        assert(occurrences(w,Event::Detach)==1 && occurrences(w,Event::Powered)==1);
        assert(!lastTimer->scheduled && q.pci.writes.size()==4);
        save(w,root,"removed");
    });
    Trace035::Trace t;
    t.publishing=true;assert(!t.next(Event::Timer,7) && !t.count);
    t.publishing=false;assert(!t.reject(Gate::Changed) && !t.reject(Gate::Inactive));
    assert(t.next(Event::Bound,8)[3]==((unsigned(Gate::Changed)<<16)|unsigned(Gate::Inactive)));
}
