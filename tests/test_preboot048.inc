// Synthetic early-match input. Reproduce just the first PCI device common
// to both registry planes. No real disks, firmware, register access or model IDs.
namespace replay048 {
enum : unsigned { Online=1, Slot=2, Link=4, DT=8, IOPP=16, NoStub=32,
                  Attached=Online|Slot|Link|DT|IOPP, Residual=Slot|Link|NoStub };
static IOPCIDevice *inject(early038::Lab &env, unsigned i, unsigned pattern) {
    auto &q=env.q;
    auto &p=q.p[i];
    auto &bridge=q.bridge[i];
    auto dt=p.m->dtChildren.at(0);
    auto pci=q.fabric.object<IOPCIDevice>();
    pci->describe("IOPCIDevice",sizeof(IOPCIDevice));
    pci->m->entry=0x100100004ULL+i;
    pci->m->dtParent=&p;
    pci->m->provider=&bridge;
    pci->m->props=dt->m->props;
    pci->m->props["vendor-id"]=q.fabric.word(0x1b21);
    pci->m->props["device-id"]=q.fabric.word(0x2463);
    pci->m->props["class-code"]=q.fabric.word(0x00060400);
    pci->m->props["revision-id"]=q.fabric.word(1);
    pci->m->props["IOPCITunnelled"]=kOSBooleanTrue;
    if (pattern&Online) p.m->props["IOPCIOnline"]=kOSBooleanTrue;
    if (pattern&Slot) p.m->props["IOPCIExpressSlotStatus"]=q.fabric.object<OSNumber>(0x40);
    if (pattern&Link) p.m->props["IOPCIExpressLinkStatus"]=q.fabric.object<OSNumber>(0x3011);
    if (pattern&DT) p.m->dtChildren={pci};
    if (pattern&IOPP) bridge.m->children={pci};
    if (pattern&NoStub) p.m->dtChildren.clear();
    if (pattern==Attached) assert(p.m->dtChildren.at(0)==bridge.m->children.at(0));
    return pci;
}
static void run() {
    struct Test {const char *label; unsigned flags;};
    constexpr Test cases[]={
        {"online",Online},{"slot",Slot},{"link",Link},{"dt-pci",DT},
        {"iopp-pci",IOPP},{"no-placeholder",NoStub},{"latched",Slot|Link},
        {"post-removal",Residual},{"attached",Attached}};
    unsigned count=0,declined=0,early=0;
    auto exercise=[&](unsigned ports,Test t,unsigned step) {
        early038::Lab env;
        IOPCIDevice *children[2]{};
        env.nhi.m->copyHook=[&](const char *key){
            if(strcmp(key,"acpi-path") || ++env.passes!=step)return;
            for(unsigned i=0;i<2;++i)if(ports&(1U<<i))children[i]=inject(env,i,t.flags);
        };
        bool ok=ports==0;
        unsigned sent=ok?2:step<=2?0:step==3?1:2;
        env.attempt(ok,sent,ok || step==5);
        assert(ok ? (env.passes==5 || env.passes==6) : env.passes==step);
        if(!ok){
            const char *expected=(t.flags&Online)?"online-property":
                (t.flags&Slot)?"slot":(t.flags&Link)?"link":
                (t.flags&IOPP)?"service-tree":"placeholder";
            auto message=[&](unsigned side){
                return "ASM4242CM prep refused pass="+std::to_string(step)+
                    " port="+std::to_string(side)+" reason="+expected+
                    " M625="+std::to_string(sent)+"\n";
            };
            assert(((ports&1) && prepRecord==message(1)) ||
                   ((ports&2) && prepRecord==message(2)));
            auto data=dynamic_cast<OSData*>(env.nhi.getProperty("ASM048FirstRefusal"));
            assert(data && data->payload.size()==32);
            auto &bytes=data->payload;
            assert(bytes[0]==1 && bytes[1]==step && (bytes[2]==1 || bytes[2]==2));
            assert(bytes[3]==sent && bytes.back()==0 && prepRecord==message(bytes[2]));
            assert(std::string(reinterpret_cast<const char*>(bytes.data()+4))==expected);
        }else assert(prepRecord[0]==0 && !env.nhi.getProperty("ASM048FirstRefusal"));
        assert(env.nhi.writes.empty() && !env.nhi.mappings);
        for(auto pci:children)if(pci)assert(!pci->reads && pci->writes.empty() && !pci->mappings);
        for(auto &p:env.q.p)assert(!p.m->linkGetters && !p.m->slotGetters && !p.reads && p.writes.empty());
        if(!ok && step==1) {
            assert(!env.nhi.reads && env.fw.commands.empty());
            for(auto pci:env.q.fabric.dev)assert(!pci->reads);
            ++early;
        }
        printf("preboot ports=%u scenario=%s change-pass=%u checks=%u accepted=%u M625=%zu published=%u PCI-writes=0 MMIO-writes=0\n",
            ports,t.label,step,env.passes,unsigned(env.started),env.fw.commands.size(),unsigned(env.nhi.m->publications));
        ++count;
        if(!ok)++declined;
    };
    exercise(0,{"empty",0},1);
    for(unsigned ports=1;ports<=3;++ports) {
        for(auto t:cases)exercise(ports,t,1);
        for(unsigned step=2;step<=5;++step)exercise(ports,{"attached",Attached},step);
    }
    assert(count==40 && declined==39 && early==27);
    for(unsigned i=0;i<7;++i){
        early038::Lab env;
        auto &p=env.q.p[0];
        switch(i){
            case 0:p.m->props["IOPCITunnelBootDefer"]=kOSBooleanTrue;break;
            case 1:p.m->props.erase("IOPCIExpressSlotStatus");break;
            case 2:p.m->failCopy=true;break;
            case 3:env.fw.fail=1;break;
            case 4:env.fw.bad=2;break;
            case 5:forceBootFlag038=true;break;
            case 6:denyFlags038=true;break;
        }
        const char *expected[]={"boot-defer","missing-status","snapshot",
            "firmware","firmware","board","flags-allocation"};
        env.attempt(false,i==3?1:i==4 || i==6?2:0,i==6);
        assert(std::string(prepRecord).find(std::string("reason=")+expected[i]+" ")!=std::string::npos);
    }
    {
        early038::Lab env;
        inject(env,1,Attached);
        propertyFail038="ASM048FirstRefusal";
        env.attempt(false,0,0);
        assert(!env.nhi.getProperty("ASM048FirstRefusal") && env.nhi.m->publications==0);
    }
    {
        early038::Lab env;
        inject(env,0,Attached);
        env.attempt(false,0,0);
        auto data=dynamic_cast<OSData*>(env.nhi.getProperty("ASM048FirstRefusal"));
        assert(data);
        auto prior=data->payload;
        env.q.p[0].m->props.erase("IOPCIOnline");
        env.passes=0;
        env.attempt(false,0,0);
        assert(data==env.nhi.getProperty("ASM048FirstRefusal") && data->payload==prior);
        assert(std::string(prepRecord).find("reason=slot ")!=std::string::npos);
    }
    printf("048d2: preservation on second refusal and diagnostic failure controls passed.\n");
    printf("048 diagnostics: 40 preboot traces and 7 fault controls validated.\n");
    printf("preboot total=%u declined=%u declined-before-any-PCI-read-or-M625=%u accepted-empty=1\n",count,declined,early);
}
}
