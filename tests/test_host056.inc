// The test observes the result of OUR probe only. The Apple driver does not
// run here, and there is no assertion of a real handoff or native tunnel.
namespace HostTest056 {
using Client=ASM4242PCIHold;
using Paths=PortsTest037::Model;
struct Wiring {
    Rack &q;
    IOService parent,root,down[2],lane,disk,up;
    OSString profile{"hold-035"};
    OSNumber zero{0},one{1},two{2},three{3},five{5},six{6},seven{7},bad{99};
    OSNumber vid{0x174c},did{0x2428},box{0xf001},host{0x174c000000000001ULL},peer{0x174c000000000002ULL};
    OSNumber dn{0x100101},us{0x100102};
    explicit Wiring(Rack &r,unsigned slot):q(r){
        q.controller.m->entry=4294968375ULL;q.n.m->entry=4294968374ULL;q.h.m->entry=4294968372ULL;
        q.h.m->props["ASMPCIProfile"]=&profile;
        q.d.m->props.clear();q.d.m->props[key(slot)]=kOSBooleanTrue;
        Paths::link(parent,q.controller,4294970464ULL);
        Paths::link(root,parent,4294970465ULL,"IOThunderboltSwitchUSB4");
        parent.m->props={{"Port Number",&five},{"Adapter Type",&two},{"Vendor ID",&vid},{"Device ID",&did}};
        root.m->props={{"Vendor ID",&vid},{"Device ID",&did},{"Depth",&zero},{"UID",&host},
            {"Route String",&zero},{"Upstream Port Number",&five}};
        for(unsigned i=0;i<2;++i){
            Paths::link(down[i],root,4294970471ULL+i);
            down[i].m->props={{"Port Number",i?&seven:&six},{"Adapter Type",&dn},
                {"Vendor ID",&vid},{"Device ID",&did},{"PCI Device",i?&one:&zero},{"PCI Function",&zero}};
        }
        Paths::link(lane,root,4294970467ULL+(slot==2?2:0));
        Paths::link(disk,lane,10005,"IOThunderboltSwitchUSB4");Paths::link(up,disk,10008);
        lane.m->props={{"Adapter Type",&one},{"Port Number",slot==2?&three:&one}};
        disk.m->props={{"Vendor ID",&vid},{"Device ID",&box},{"UID",&peer},{"Depth",&one},
            {"Route String",slot==2?&three:&one},{"Upstream Port Number",&one}};
        up.m->props={{"Port Number",&three},{"Adapter Type",&us},{"Vendor ID",&vid},{"Device ID",&box}};
    }
    static const char *key(unsigned slot){
        assert(slot<=2);
        return slot?(slot==1?"ASMHostOne040":"ASMHostTwo040"):"ASMPollWake040";
    }
    void enter(){
        q.wake();q.tick();
        assert(q.phase()==Phase::Live && !q.number("ASMPollFault"));
    }
    void unchanged(){
        assert(!held);
        for(IOService *s:{&root,&parent,&down[0],&down[1],&lane,&disk,&up})assert(s->m->refs==1);
        assert(q.h.m->refs==2 && q.n.m->refs==2 && q.controller.m->refs==2);
    }
    void expect(IOService &s,OSNumber &type,bool pick){
        Client hold;hold.m->provider=&s;hold.m->props["Adapter Type"]=&type;
        SInt32 score=911;
        const auto count=PortTrace037::log.count();
        const auto saved=requests;
        const auto writes=q.pci.writes;
        auto reads=q.pci.reads;
        std::vector<uint32_t> bar(std::begin(q.mem.words),std::end(q.mem.words));
        auto children=s.m->children;
        s.m->children.push_back(&hold);
        auto result=hold.probe(&s,&score);
        s.m->children=children;
        assert(result==(pick?nullptr:&hold) && score==(pick?911:16384));
        assert(!hold.m->publications && hold.m->counters.empty() && PortTrace037::log.count()==count);
        assert(requests==saved && q.pci.writes==writes && reads==q.pci.reads);
        assert(!std::memcmp(bar.data(),q.mem.words,sizeof(q.mem.words)));
        unchanged();
    }
    void holdUp(){
        Client claim;
        Paths::claim(claim,up,us,10009);
        assert(PortTrace037::log.count()>=1);
        claim.stop(&up);unchanged();
    }
};
}
static void tests056(){
    using HostTest056::Wiring;
    unsigned refused=0,total=0;
    const auto before=checks;
    for(unsigned mode:{0,1,2})exercise([&](Rack &q){
        Wiring w(q,mode);w.enter();
        assert(q.number("ASM056Socket")==mode && q.number("ASM056Port")==0);
        assert(q.number("ASM056Stage")==(mode?3:0) && !q.number("ASM056Closed"));
        w.expect(w.up,w.us,false);
        for(unsigned i=0;i<2;++i){
            w.expect(w.down[i],w.dn,i+1==mode);
            w.expect(w.down[i],w.dn,false);
        }
        q.tick(1000);
        assert(q.number("ASM056Port")==(mode?w.down[mode-1].m->entry:0));
        assert(q.number("ASM056PCI")==(mode?q.p[mode-1].m->entry:0));
        assert(q.number("ASM056Bridge")==(mode?q.bridge[mode-1].m->entry:0));
        assert(q.number("ASM056Stage")==(mode?4:0));
        for(unsigned j=0;j<3;++j){
            q.d.m->props.clear();q.d.m->props[Wiring::key(j)]=kOSBooleanTrue;
            assert(q.ctl.setProperties(&q.d)==kIOReturnNotReady);
        }
        w.holdUp();++total;
    });
    for(unsigned mode:{1,2}){
        exercise([&](Rack &q){
            Wiring w(q,mode);q.cold();
            auto d=q.d.m->props;
            administrator=false;
            assert(q.ctl.setProperties(&q.d)==kIOReturnNotPrivileged);
            administrator=true;
            for(auto key:{"ASMPollWake039","ASMPollWake038","ASMPollWake031","ASMHostOne031","ASMPollWake040 " }){
                q.d.m->props={{key,kOSBooleanTrue}};
                assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument);++refused;
            }
            q.d.m->props=d;q.d.m->props["ASMPollWake040"]=kOSBooleanTrue;
            assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument);
            q.d.m->props={{Wiring::key(mode),&w.one}};
            assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument);
            assert(requests.empty() && !q.pci.mappings && !q.number("ASM056Stage"));
            q.d.m->props=d;
            assert(!q.ctl.setProperties(&q.d));
            // Registration alone must never allow an adapter to be skipped.
            w.expect(w.down[mode-1],w.dn,false);
        });
        exercise([&](Rack &q){
            Wiring w(q,mode);w.enter();
            auto &p=w.down[mode-1];
            // Previous matched identities stay valid. Each extra qualification
            // failure must fall back to the original protected probe result.
            for(auto key:{"PCI Device","PCI Function"}){
                auto value=p.getProperty(key);
                p.m->props.erase(key);w.expect(p,w.dn,false);
                for(auto bad:std::vector<OSObject *>{&w.bad,&w.profile,kOSBooleanTrue}){
                    p.m->props[key]=bad;w.expect(p,w.dn,false);++refused;
                }
                p.m->props[key]=value;
            }
            for(auto key:{"PCI Entry ID","PCI Path","Tunnel Endpoint GUID","Tunnel Endpoint Device Vendor ID","Tunnel Endpoint Device Model ID"}){
                p.m->props[key]=&w.zero;w.expect(p,w.dn,false);p.m->props.erase(key);++refused;
            }
            for(auto key:{"Depth","UID","Upstream Port Number"}){
                auto saved=w.root.getProperty(key);w.root.m->props[key]=&w.bad;
                w.expect(p,w.dn,false);w.root.m->props[key]=saved;++refused;
            }
            for(auto key:{"Vendor ID","Device ID"}){
                auto saved=w.parent.getProperty(key);w.parent.m->props[key]=&w.bad;
                w.expect(p,w.dn,false);w.parent.m->props[key]=saved;++refused;
            }
            for(IOService *s:std::vector<IOService *>{&q.controller,&q.n,&q.h,&q.pci,&p,&w.parent,&w.root}){
                const auto saved=s->m->entry;s->m->entry=0;w.expect(p,w.dn,false);
                s->m->entry=q.p[mode-1].m->entry;w.expect(p,w.dn,false);
                s->m->entry=saved;refused+=2;
            }
            for(IOService *s:std::vector<IOService *>{&q.controller,&q.n,&q.h,&q.pci,&p,&w.parent,&w.root}){
                p.m->copyHook=[&](const char *k){if(!std::strcmp(k,"PCI Function"))s->m->inactive=true;};
                w.expect(p,w.dn,false);assert(s->m->inactive);s->m->inactive=false;p.m->copyHook=nullptr;++refused;
            }
            for(IOService *s:std::vector<IOService *>{&q.controller,&q.n,&q.h,&p,&w.parent,&w.root}){
                auto old=s->m->provider;
                p.m->copyHook=[&](const char *k){if(!std::strcmp(k,"PCI Function"))s->m->provider=nullptr;};
                w.expect(p,w.dn,false);assert(!s->m->provider);s->m->provider=old;p.m->copyHook=nullptr;++refused;
            }
            w.expect(p,w.dn,true);w.expect(p,w.dn,false);++total;
        });
        for(unsigned reason=0;reason<4;++reason)exercise([&](Rack &q){
            Wiring w(q,mode);w.enter();
            if(reason==0)nowNS+=10000000000ULL;
            else if(reason==1)q.h.lateSleep();
            else if(reason==2)q.h.systemWillShutdown(1);
            else {q.h.setPowerState(0,&q.h);}
            w.expect(w.down[mode-1],w.dn,false);
            w.expect(w.up,w.us,false);++refused;
        });
        for(unsigned failure=0;failure<4;++failure)exercise([&](Rack &q){
            Wiring w(q,mode);
            if(failure==0)q.h.m->entry=0;
            if(failure==1)q.n.m->entry=q.controller.m->entry;
            if(failure==2)q.controller.m->entry=q.pci.m->entry;
            if(failure==3)q.h.m->entry=q.p[mode-1].m->entry;
            q.cold();assert(q.ctl.setProperties(&q.d)!=kIOReturnSuccess);
            assert((requests==std::vector<unsigned long>{0}) && q.pci.writes.empty() && !q.number("ASM056Port"));
            w.expect(w.down[mode-1],w.dn,false);++refused;
        });
    }
    printf("056: %u simulated board runs; %u extra refusal checks; %u complete selections including protected default. No Apple matching invoked.\n",checks-before,refused,total);
}
