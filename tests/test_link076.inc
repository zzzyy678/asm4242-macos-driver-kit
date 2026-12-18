// All objects, property mutations, clocks and power callbacks are simulated.
static void testLink076(){
    unsigned cold=0,late=0,conflicts=0,authority=0;
    auto idle=[](Rack &q){
        assert(!q.pci.mappings && q.pci.writes.empty() && requests.empty() &&
               changes.empty() && !held && q.h.m->publications==0);
    };
    // Mutate every bit, all short lengths and longer payloads with a
    // matching prefix. Also test removal, a type mismatch and null bytes.
    for(unsigned at=0;at<2;++at)for(unsigned n=0;n<83;++n){
        Rack q;
        auto &props=q.h.m->props;
        auto data=dynamic_cast<OSData *>(props.at("linkDetails"));
        assert(data && data->m->refs==1);
        if(at)q.cold();
        if(n<64)data->payload[n/8]^=1U<<(n%8);
        else if(n<80)data->payload.resize(n-64+(n>=72));
        else if(n==80)props.erase("linkDetails");
        else if(n==81)props["linkDetails"]=kOSBooleanTrue;
        else data->noBytes073=true;
        if(at){
            assert(q.ctl.setProperties(&q.d)==kIOReturnNotReady);
            ++late;
        }else{
            assert(!q.start() && !q.pci.owner);
            ++cold;
        }
        assert(data->m->refs==1);
        idle(q);
    }
    for(uint32_t n:{0U,1U,3U,4U,0xffffffffU})for(unsigned at:{0U,1U,127U,128U}){
        Rack q;
        assert(q.start());
        if(at)q.tick(at);
        q.controller.put(0xe0,n);
        if(at<128){
            q.tick();
            assert(q.number("ASM076ControllerWidth")==n && !lastTimer->scheduled);
        }
        assert(q.ctl.setProperties(&q.d)!=0);
        idle(q);++late;
    }
    for(unsigned i=0;i<14;++i){
        early038::Lab env;
        auto &p=env.entry(i)->m->props;
        assert(!p.count("linkDetails"));
        p["linkDetails"]=kOSBooleanTrue;
        // The three other PCI functions are siblings, not providers.
        const bool sibling=i>=4 && i<=6;
        env.attempt(sibling,sibling?2:0,sibling?1:0);
        assert(p.at("linkDetails")==kOSBooleanTrue);
        idle(env.q);if(!sibling)++conflicts;
    }
    {
        Rack q;
        q.cold();
        assert(q.number("ASM076ControllerWidth")==2);
        for(auto old:{"ASMPollWake0315","ASMHostOne0315","ASMHostTwo0315",
                      "ASMInspectEnclosure0315","ASMConnectEnclosure0315","ASMReconnectEnclosure0315"}){
            q.d.m->props.clear();
            q.d.m->props[old]=kOSBooleanTrue;
            assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument);
            ++authority;idle(q);
        }
    }
    printf("076: %u malformed policies, %u late or ineffective policies, %u provider conflicts and %u prior commands rejected.\n",cold,late,conflicts,authority);
}
