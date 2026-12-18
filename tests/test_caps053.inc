// Both layers operate on the same mock registry. The number arrays are
// derived from three live reads, independent of the driver header.
static void tests053(){
    unsigned early=0,late=0,flips=0;
    exercise([&](Rack &q){
        Poll029::Reservation guard{};
        auto &f=q.fabric;
        assert(guard.validate(&q.pci));
        for(unsigned i=0;i<10;++i){
            auto &v=f.dev[i]->m->props;
            auto refuse=[&](bool initial){
                if(i!=8){
                    Scope038::Scope check;
                    const bool first=check.check(&q.pci);
                    assert(first!=initial);
                    if(initial)++early;
                }
                assert(!guard.validate(&q.pci));
                ++late;
            };
            for(auto name:{"ASM4242-Port016","PCIHotplugCapable","pci-splay-mask",
                       "pci-max-payload-size","pci-ep-max-read-request-size"}){
                assert(!v.count(name));v[name]=f.word(0);refuse(true);v.erase(name);
            }
            if(i!=3){
                assert(!v.count(Budget036::tag));v[Budget036::tag]=f.raw("01");
                refuse(true);v.erase(Budget036::tag);
            }else{
                auto expected=v.at(Budget036::tag);
                for(auto s:{"","00","0100","0101","02","ff"}){
                    v[Budget036::tag]=f.raw(s);refuse(true);
                }
                v[Budget036::tag]=expected;
            }
            const char *keys[]={"IOPCIExpressCapabilities","IOPCIExpressDeviceCapabilities",
                "IOPCIExpressLinkCapabilities","IOPCIExpressSlotCapabilities"};
            for(unsigned z=0;z<4;++z){
                const char *k=keys[z];auto value=observed053[i][z];const bool link=z==2;
                if(!value){
                    assert(!v.count(k));v[k]=f.object<OSNumber>(0);refuse(false);v.erase(k);
                    continue;
                }
                auto expected=v.at(k);
                v.erase(k);refuse(link);
                v[k]=f.word(value);refuse(link);
                v[k]=f.object<OSNumber>(uint64_t(value)|0x100000000ULL);refuse(link);
                for(unsigned bit=0;bit<32;++bit){
                    v[k]=f.object<OSNumber>(value^(1U<<bit));refuse(link);++flips;
                }
                v[k]=expected;
            }
            if(i>=8)for(auto key:{"IOPCIHotPlug","IOPCILinkChange","IOPCITunnelLinkChange"}){
                assert(!v.count(key));v[key]=kOSBooleanTrue;refuse(true);v.erase(key);
            }
            assert(guard.validate(&q.pci));
        }
        assert(q.pci.writes.empty() && requests.empty() && changes.empty() && !q.pci.mappings);
        for(auto x:f.dev)assert(!x->reads && x->writes.empty());
    });
    for(auto key:{"ASMPollWake037","ASMPollWake038"})exercise([&](Rack &q){
        q.cold();q.d.m->props.clear();q.d.m->props[key]=kOSBooleanTrue;
        assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument && requests.empty() && !q.pci.mappings);
    });
    exercise([](Rack &q){
        auto &x=q.prep038.m->props;
        x["ASM038PreparedIDs"]=x.at(Scope038::key);
        x.erase(Scope038::key);Poll029::Reservation guard{};
        assert(!guard.validate(&q.pci) && guard.reason()==unsigned(Budget036::Why::Generation));
    });
    for(unsigned i=0;i<10;++i)exercise([&](Rack &q){
        q.cold();
        q.fabric.dev[i]->m->props.erase("IOPCIExpressDeviceCapabilities");
        assert(q.ctl.setProperties(&q.d)==kIOReturnNotReady && q.phase()==Phase::Ended);
        assert(q.pci.writes.empty() && requests.empty() && changes.empty() && !q.pci.mappings);
    });
    assert(flips==34*32);
    printf("039: %u capability bit flips, %u early refusals and %u late refusals. Missing late capability stopped wake at all 10 devices.\n",flips,early,late);
}
