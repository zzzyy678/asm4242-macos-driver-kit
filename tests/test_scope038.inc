// Real preparation method + false hardware, including its two-reply exchange.
namespace early038 {
struct Lab {
    std::unique_ptr<Rack> storage{new Rack};
    Rack &q=*storage;
    ASM4242NativePrep prep;
    IOACPIPlatformDevice fw;
    IOPCIDevice &nhi=q.pci;
    unsigned passes=0;
    bool started=false;
    Lab(){
        assert(!firmware038 && !held);
        invalidate038=missingIterator038=denyStamp038=denyFlags038=forceBootFlag038=false;
        propertyFail038.clear();num038=denyNum038=sleeps038=0;onSleep038=nullptr;
        firmware038=&fw;
        prep.describe("ASM4242NativePrep",0x88);
        prep.m->props["ASMNativeHandoff"]=kOSBooleanTrue;
        prep.m->provider=&nhi;
        nhi.m->props.erase("ASMNativeReady");nhi.m->props.erase("TBTFlags");
        nhi.m->children={&prep};
        nhi.m->copyHook=[this](const char *k){if(std::string(k)=="acpi-path")++passes;};
    }
    ~Lab(){
        if(started)prep.stop(&nhi);
        if(work048 && work048->obj==&prep){
            if(pending048>nowNS)nowNS=pending048;
            pending048=0;
            work048->cb(work048->obj,work048);
            assert(!work048);
        }
        if(prep.getProperty("ASM048Bridges"))prep.removeProperty("ASM048Bridges");
        if(prep.getProperty("ASM048Departed"))prep.removeProperty("ASM048Departed");
        if(prep.getProperty("ASM048AttachedWitness"))prep.removeProperty("ASM048AttachedWitness");
        if(nhi.getProperty("ASM048FirstRefusal"))nhi.removeProperty("ASM048FirstRefusal");
        if(prep.getProperty("ASM040Placeholders"))prep.removeProperty("ASM040Placeholders");
        if(prep.getProperty(Scope038::key))prep.removeProperty(Scope038::key);
        assert(!nhi.getProperty("ASM048ObserverActive"));
        assert(!nhi.getProperty("TBTFlags") && !nhi.getProperty("ASMNativeReady"));
        assert(fw.m->refs==1 && truth.m->refs==1 && prep.m->refs==1);
        firmware038=nullptr;invalidate038=missingIterator038=denyStamp038=denyFlags038=forceBootFlag038=false;
        onSleep038=nullptr;propertyFail038.clear();
    }
    IOService *entry(unsigned i){
        assert(i<14);
        if(i<8)return q.fabric.dev[i];
        if(i<12)return q.fabric.link[i-8];
        if(i==12)return &q.pp;
        return &nhi;
    }
    void attempt(bool expect,unsigned sent,unsigned sleeps){
        assert(!started && !passes);
        prepRecords=0;
        prepRecord[0]=0;
        started=prep.start(&nhi);
        assert(prepRecords==unsigned(!started));
        if(!started){
            std::string suffix=" M625="+std::to_string(sent)+"\n";
            assert(std::string(prepRecord).find(suffix)!=std::string::npos);
        }
        assert(started==expect && fw.commands.size()==sent && sleeps038==sleeps);
        assert(!nhi.mappings && changes.empty() && requests.empty() && !held);
        for(auto pci:q.fabric.dev)assert(pci->writes.empty());
        assert(nhi.m->publications==unsigned(expect) && !!nhi.getProperty("TBTFlags")==expect &&
               !!nhi.getProperty("ASMNativeReady")==expect);
        if(expect){
            auto d=dynamic_cast<OSData *>(prep.getProperty(Scope038::key));
            assert(d && d->payload==q.ids038.payload && (passes==5 || passes==6) && num038==4);
            assert(nhi.m->props.at("ASMNativeReady")==kOSBooleanTrue);
        }
    }
};
static void drive(){
    unsigned scenarios=0;
    {
        Lab env;
        env.nhi.m->busy=4;
        for(auto x:env.q.fabric.dev)x->m->busy=2;
        for(auto s:env.q.fabric.link)s->m->busy=1;
        env.attempt(true,2,1);
        Poll029::Reservation check{};
        assert(!check.validate(&env.nhi));
        for(auto x:env.q.fabric.dev)x->m->busy=0;
        for(auto s:env.q.fabric.link)s->m->busy=0;
        assert(check.validate(&env.nhi));
        env.nhi.m->children.push_back(&env.q.h);
        env.q.cold();
        auto &d=env.q.d.m->props;
        d.clear();d["ASMPollWake037"]=kOSBooleanTrue;
        assert(env.q.ctl.setProperties(&env.q.d)==kIOReturnBadArgument && requests.empty());
        ++scenarios;
    }
    for(auto table:{original036,unbounded036,previous036}){
        Lab env;env.q.fabric.layout(table);env.attempt(false,0,0);
        for(auto x:env.q.fabric.dev)assert(!x->reads);
        ++scenarios;
    }
    // A change at each of the five boundaries must stop the next operation.
    // Distinct pointers may have an unchanged BDF; IDs still have to match.
    for(unsigned step=1;step<=5;++step)for(unsigned n=0;n<14;++n){
        Lab env;
        env.nhi.m->copyHook=[&](const char *key){
            if(!strcmp(key,"acpi-path") && ++env.passes==step)
                env.entry(n)->m->entry=step==1?0:0x211110000ULL+n;
        };
        env.attempt(false,step<=2?0:step==3?1:2,step==5?1:0);
        assert(env.passes==step && !env.prep.getProperty(Scope038::key));++scenarios;
    }
    for(unsigned n=0;n<14;++n){
        Lab env;
        env.attempt(true,2,1);
        env.entry(n)->m->entry+=128;
        Poll029::Reservation guard{};
        assert(!guard.validate(&env.nhi) && guard.reason()==unsigned(Budget036::Why::Generation));
        ++scenarios;
    }
    for(unsigned j=0;j<23;++j){
        Lab env;
        unsigned sent=0,wait=0;
        switch(j){
            case 0:firmware038=nullptr;break;
            case 1:env.fw.okay=false;break;
            case 2:forceBootFlag038=true;break;
            case 3:env.fw.fail=sent=1;break;
            case 4:env.fw.fail=sent=2;break;
            case 5:env.fw.bad=sent=1;break;
            case 6:env.fw.bad=sent=2;break;
            case 7:env.fw.empty=sent=1;break;
            case 8:env.fw.empty=sent=2;break;
            case 9:case 10:case 11:case 12:denyNum038=j-8;sent=(j-9)/2;break;
            case 13:denyFlags038=true;sent=2;wait=1;break;
            case 14:denyStamp038=true;sent=2;wait=1;break;
            case 15:propertyFail038="TBTFlags";sent=2;wait=1;break;
            case 16:propertyFail038="ASMNativeReady";sent=2;wait=1;break;
            case 17:invalidate038=true;break;
            case 18:missingIterator038=true;break;
            case 19:env.fw.onRequest=[&]{env.q.fabric.dev[3]->m->props.erase(Budget036::tag);};sent=1;break;
            case 20:onSleep038=[&]{env.nhi.owner=&env.q.ctl;};sent=2;wait=1;break;
            case 21:env.prep.m->startFails=true;break;
            case 22:env.q.fabric.dev[3]->config[0]=0;break;
        }
        env.attempt(false,sent,wait);++scenarios;
    }
    printf("038 startup: %u guarded handoff and refusal exercises, all with synthetic firmware.\n",scenarios);
}
static void invalid(){
    unsigned field=0,bits=0;
    Lab env;
    for(unsigned n=0;n<14;++n){
        auto svc=env.entry(n);
        auto check=[&](){
            Scope038::Scope x;
            assert(!x.check(&env.nhi) && !x.ready());
            ++field;
        };
        svc->m->inactive=true;check();svc->m->inactive=false;
        auto id=svc->m->entry;
        svc->m->entry=env.entry((n+1)%14)->m->entry;check();svc->m->entry=id;
        if(n){
            auto p=svc->m->provider;svc->m->provider=nullptr;
            check();svc->m->provider=p;
        }
        if(n>=8 && n<13){
            auto label=svc->m->name;
            svc->m->name="IOService";check();svc->m->name=label;
            continue;
        }
        auto pci=dynamic_cast<IOPCIDevice *>(svc);
        assert(pci);
        auto &props=pci->m->props;
        for(auto k:{"pcidebug","acpi-path","vendor-id","device-id","class-code","IOPCIResourced"}){
            auto old=props.at(k);
            props.erase(k);check();props[k]=&env.q.flag;check();props[k]=old;
        }
        for(auto k:{"IOPCIHotPlug","PCI-Thunderbolt","IOPCITunnelID","IOPCITunnelled","IOPCILinkChange"}){
            assert(!props.count(k));props[k]=kOSBooleanTrue;check();props.erase(k);
        }
        pci->fn^=1;check();pci->fn^=1;
        pci->number^=1;check();pci->number^=1;
        if(n<8){
            props["assigned-addresses"]=&env.q.flag;check();props.erase("assigned-addresses");
            auto b=props["IOPCIConfigured"];props.erase("IOPCIConfigured");check();props["IOPCIConfigured"]=b;
        }
        for(auto name:{"IOPCITunnelLinkChange","IOPCIHPType",Budget036::tag}){
            auto it=props.find(name);
            auto old=it==props.end()?nullptr:it->second;
            if(old)props.erase(name);else props[name]=&env.q.flag;
            check();
            if(old)props[name]=old;else props.erase(name);
        }
        if(n==4 || n==5)for(auto k:{"IOPCIOnline","IOPCITunnelBootDefer"}){
            props[k]=kOSBooleanTrue;check();props.erase(k);
        }
        auto x=dynamic_cast<OSData *>(props.at(n==13?"assigned-addresses":"ranges"));assert(x);
        for(auto &a:x->payload)for(unsigned i=0;i<8;++i){
            a^=uint8_t(1U<<i);check();a^=uint8_t(1U<<i);++bits;
        }
    }
    assert(bits==(96*8+40)*8);
    assert(!env.nhi.reads && env.fw.commands.empty() && changes.empty() && requests.empty());
    for(auto x:env.q.fabric.dev)assert(!x->reads && x->writes.empty());
    Scope038::Scope last;
    for(unsigned n=0;n<5;++n)assert(last.check(&env.nhi) && last.ready()==(n==4));
    assert(!last.check(&env.nhi) && !last.ready() && !last.check(&env.nhi));
    printf("038 early registry: %u invalid data cases including %u individual range/BAR bits rejected.\n",field,bits);
}
static void stamp(){
    unsigned bits=0;
    Lab env;env.attempt(true,2,1);
    auto d=dynamic_cast<OSData *>(env.prep.getProperty(Scope038::key));
    Poll029::Reservation guard{};
    assert(guard.validate(&env.nhi));
    for(auto &a:d->payload)for(unsigned j=0;j<8;++j){
        a^=uint8_t(1U<<j);assert(!guard.validate(&env.nhi));a^=uint8_t(1U<<j);++bits;
    }
    assert(bits==14*64);
    auto prev=d->payload;
    d->payload.pop_back();assert(!guard.validate(&env.nhi));d->payload=prev;
    d->payload.push_back(0);assert(!guard.validate(&env.nhi));d->payload=prev;
    invalidate038=true;assert(!guard.validate(&env.nhi));invalidate038=false;
    missingIterator038=true;assert(!guard.validate(&env.nhi));missingIterator038=false;
    env.nhi.m->children.push_back(&env.prep);assert(!guard.validate(&env.nhi));env.nhi.m->children.pop_back();
    env.prep.m->inactive=true;assert(!guard.validate(&env.nhi));env.prep.m->inactive=false;
    env.prep.m->provider=nullptr;assert(!guard.validate(&env.nhi));env.prep.m->provider=&env.nhi;
    assert(guard.validate(&env.nhi));
    printf("038 prepared IDs: %u individual bits and missing, changed and duplicate clients rejected.\n",bits);
}
}
static void scopeTests038(){
    early038::drive();early038::invalid();early038::stamp();
}
