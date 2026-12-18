static void tests078(){
    using PeerTest061::Scene;
    unsigned n=0;
    // Different first peers and hosts on independent boots. Pin identity across
    // replug, reject a different valid UID or DROM revision before link recovery.
    for(unsigned slot:{1,2})for(unsigned variant=0;variant<4;++variant)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot,(0x174cULL<<48)+256+variant);
        auto &w=s.w;
        w.peer.value=(0x174cULL<<48)+2048+variant;
        w.box.value=0xf100+variant;
        s.put(w.disk,"Device Vendor ID",0xf240);
        s.put(w.disk,"Device Model ID",0xf320+variant);
        s.put(w.disk,"Device Model Revision",3);
        s.attach(0,true);w.expect(w.up,w.us,true);s.detach();
        s.attach(1,false);w.expect(w.up,w.us,true);s.detach();
        s.attach(2,true);
        if(variant==0)w.peer.value+=7;
        if(variant==1)s.put(w.disk,"Device Model Revision",4);
        if(variant==2)w.box.value++;
        if(variant==3)w.host.value+=19;
        w.expect(w.up,w.us,false);
        assert(q.p[0].writes.empty() && q.p[1].writes.empty());
        s.detach();q.tick();assert(q.number("ASM078State")&4);++n;
    });
    for(unsigned which=0;which<5;++which)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        fail078=which==0;q.cold();fail078=false;
        if(which==0)assert(!work078);
        else{
            if(which==1)q.ctl.stop(&q.controller);
            if(which==2)q.h.m->props.erase("ASMAutoDual078");
            if(which==3)q.controller.put(0xe0,1U);
            if(which==4)q.p[0].m->dtChildren.clear();
            run078();
        }
        assert(requests.empty() && q.pci.writes.empty() && !q.pci.mappings);++n;
    });
    for(unsigned slot:{1,2})for(unsigned test=0;test<27;++test)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        Scene s(q,slot);
        auto &w=s.w;
        const auto stub=q.p[s.index].m->dtChildren.at(0)->m->entry;
        for(unsigned j=0;j<4;++j){
            nowNS+=90000000000ULL;
            s.attach(j,(j%2)==0);
            w.expect(w.up,w.us,true);
            s.detach();
            q.p[slot-1].m->dtChildren.clear();
        }
        q.tick();assert(q.number("ASM078Offers")==4 && q.number("ASM078Used")==1u<<(slot-1));
        s.attach(test==1?3:4,true);
        switch(test){
        case 0:w.disk.m->props["UID"]=&w.host;break;
        case 1:break;
        case 2:w.disk.m->props["Route String"]=&w.five;break;
        case 3:w.down[s.other].m->props.erase("PCI Entry ID");break;
        case 4:q.p[s.other].m->props.erase("Thunderbolt Path");break;
        case 5:w.up.m->props["PCI Path"]=&w.host;break;
        case 6:q.bridge[s.other].m->children.push_back(&w.disk);break;
        case 7:s.apple.m->entry+=60000;break;
        case 8:w.down[s.index].m->props.erase("PCI Path");break;
        case 9:s.stray.m->entry+=70000;break;
        case 24:q.p[s.other].m->dtChildren.at(0)->m->entry=stub;break;
        default:Residue073::change(q,s.other,test-10);break;
        }
        w.expect(w.up,w.us,false);s.detach();
        nowNS+=2000000000ULL;q.tick();
        assert(q.number("ASM078State")&4);++n;
    });
    for(unsigned slot:{1,2})exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        Scene s(q,slot);auto &w=s.w;
        for(unsigned j=0;j<16;++j){
            const unsigned dest=(j%2)?3-slot:slot;
            s.attach(j,j%3==0);
            auto &lane=s.lane(2*dest-1);
            if(dest!=slot){
                lane.m->children=w.lane.m->children;
                lane.m->children[0]->m->provider=&lane;
                w.lane.m->children.clear();
            }
            w.disk.m->props["Route String"]=dest==1?&w.one:&w.three;
            w.expect(w.up,w.us,true);
            lane.m->children.clear();s.detach();
            q.p[dest-1].m->dtChildren.clear();
            q.tick();
            assert(q.number("ASM078Offers")==j+1 && q.number("ASM078State")==1);
        }
        assert(q.number("ASM078Used")==3);++n;
    });
    printf("078: %u fixtures, two host orders, delayed start, stop, 32 cross-socket and 216 repeated matching probes plus eight identity cases, stale/foreign rejection.\n",n);
}
