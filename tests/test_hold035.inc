// Exercise the assembled IOService against the measured host, then
// synthetic routes, scope errors, detach during matching and malformed data.
static void holdTests(){
    struct Port {unsigned num,kind,vendor,device;bool pci;};
    const Port data[]={
#include "ports035.inc"
    };
    auto env=std::make_unique<Rack>();
    Rack &q=*env;
    q.wake();q.tick();
    assert(q.phase()==Phase::Live);
    const auto writes=q.pci.writes;
    const auto requestsBefore=requests;
    const std::vector<uint32_t> bar(std::begin(q.mem.words),std::end(q.mem.words));
    // The running Control holds one additional reference to each of these.
    assert(q.h.m->refs==2 && q.n.m->refs==2 && q.controller.m->refs==2);
    IOService host,root,port;
    OSNumber zero(0),two(2),five(5),six(6),vendor(0x174c),device(0x2428),down(0x100101),up(0x100102);
    OSString profile("hold-035");
    q.h.m->props["ASMPCIProfile"]=&profile;
    host.describe("IOThunderboltPort",0x88);root.describe("IOThunderboltSwitchUSB4",0x88);
    port.describe("IOThunderboltPort",0x88);
    host.m->provider=&q.controller;root.m->provider=&host;port.m->provider=&root;
    host.m->props={{"Port Number",&five},{"Adapter Type",&two}};
    root.m->props={{"Route String",&zero},{"Vendor ID",&vendor},{"Device ID",&device}};
    auto basicProps=[&](){
        port.m->props={{"Adapter Type",&down},{"Port Number",&six},{"Vendor ID",&vendor},{"Device ID",&device}};
    };
    unsigned accept=0,refuse=0;
    auto attempt=[&](OSNumber &type,bool ok){
        ASM4242PCIHold g;
        g.m->provider=&port;g.m->props["Adapter Type"]=&type;
        SInt32 s=9;
        assert(!g.probe(&port,nullptr) && !g.probe(nullptr,&s) && !g.probe(&q.controller,&s));
        assert(!g.start(nullptr) && !g.start(&host));
        assert(g.probe(&port,&s)==(ok?&g:nullptr));
        assert(s==(ok?16384:9));
        assert(g.m->counters.empty() && !g.m->publications);
        assert(g.start(&port)==ok);
        if(ok){
            assert(g.m->publications==1 && g.m->counters.size()==1 &&
                   g.m->counters.at("ASMPCIHoldActive")==type.value);
            g.stop(&port);++accept;
        }else{
            assert(g.m->counters.empty() && !g.m->publications);++refuse;
        }
        assert(q.h.m->refs==2 && q.n.m->refs==2 && q.controller.m->refs==2);
        for(OSObject *x:std::vector<OSObject *>{&port,&root,&host,&profile,
                    &q.pci,&vendor,&device,&zero,&six,&five,&two,&up,&down})assert(x->m->refs==1);
        assert(port.m->counters.empty() && root.m->counters.empty() && !port.m->publications);
    };
    for(auto p:data){
        OSNumber n(p.num),t(p.kind),v(p.vendor),d(p.device);
        port.m->props={{"Port Number",&n},{"Adapter Type",&t},{"Vendor ID",&v},{"Device ID",&d}};
        attempt(down,p.pci);attempt(up,false);attempt(t,p.pci);
        assert(n.m->refs==1 && t.m->refs==1 && v.m->refs==1 && d.m->refs==1);
    }
    basicProps();
    for(unsigned i=0;i<256;++i){six.value=i;attempt(down,i==6 || i==7);}
    six.value=6;
    std::array<IOService,32> hops;
    for(auto &h:hops)h.describe("IOThunderboltPort",0x88);
    for(auto type:{&up,&down}){
        basicProps();port.m->props["Adapter Type"]=type;
        if(type==&up){
            for(unsigned i=0;i<hops.size();++i){
                hops[i].m->provider=i?&hops[i-1]:&root;
                port.m->provider=&hops[i];attempt(up,i+4<=32);
            }
            for(auto &h:hops)assert(h.m->refs==1);
            port.m->provider=&root;
            port.m->props.erase("Port Number");port.m->props.erase("Vendor ID");port.m->props.erase("Device ID");
        }
        attempt(*type,true);
        for(auto obj:std::vector<IOService *>{&port,&root,&host,&q.controller,&q.n,&q.h,&q.pci}){
            obj->m->inactive=true;attempt(*type,false);obj->m->inactive=false;
            if(obj!=&q.pci){
                auto prior=obj->m->provider;
                obj->m->provider=nullptr;attempt(*type,false);
                obj->m->provider=obj;attempt(*type,false);
                obj->m->provider=prior;
                obj->m->otherParent=&six;attempt(*type,false);obj->m->otherParent=nullptr;
            }
        }
        for(auto field:{"ASMPCIProfile","Hardware Owner","CFBundleIdentifier"}){
            auto &x=q.h.m->props.at(field);
            auto saved=x;x=&two;attempt(*type,false);x=saved;
        }
        for(auto field:{"acpi-path","ASMNativeReady"}){
            auto &x=q.pci.m->props.at(field);
            auto saved=x;x=nullptr;attempt(*type,false);x=saved;
        }
        for(auto field:{"IOPCITunnelID","Stage2_CM_Mode"}){
            q.pci.m->props[field]=kOSBooleanTrue;attempt(*type,false);q.pci.m->props.erase(field);
        }
        for(auto obj:std::vector<IOService *>{&port,&q.controller,&q.n,&q.h}){
            auto saved=obj->m->name;obj->m->name="AppleThunderboltIPPort";
            attempt(*type,false);obj->m->name=saved;
        }
        auto path=q.path.value;q.path.value+="X";attempt(*type,false);q.path.value=path;
        auto real=type->value;type->value+=uint64_t(1)<<32;attempt(*type,false);type->value=real;
        IOService other;
        other.describe("ASM4242PollHAL",sizeof(q.h));other.m->provider=&q.pci;other.m->props=q.h.m->props;
        q.n.m->provider=&other;attempt(*type,false);q.n.m->provider=&q.h;
        ASM4242PCIHold g;
        g.m->provider=&port;g.m->props["Adapter Type"]=type;
        SInt32 s=0;
        assert(g.probe(&port,&s)==&g);
        q.h.m->inactive=true;assert(!g.start(&port));q.h.m->inactive=false;
        g.m->startFails=true;assert(!g.start(&port));assert(!g.m->publications);
    }
    basicProps();
    for(auto v:{&zero,&device,&vendor,&five,&two}){
        v->value++;attempt(down,false);v->value--;
    }
    assert(q.pci.writes==writes && requestsBefore==requests && !memcmp(bar.data(),q.mem.words,sizeof(q.mem.words)));
    assert(accept>30 && refuse>300);
    printf("035: 10 recorded router ports, %u accepted and %u rejected mock matches. No change to PCI, power requests or BAR.\n",accept,refuse);
}
