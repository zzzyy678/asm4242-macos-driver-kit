static void storage046(){
    using namespace CoexistTest046;
    auto before=checks;
    for(unsigned slot:{1,2})for(unsigned row=1;row<=63;++row)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);config(s);
        auto &w=s.w;
        Network net(s);
        // Asymmetric IP hop numbers. RX points at the current TX hop.
        net.start(0x90000000U,0x90003000U,256,0x2000c,3,7);
        const unsigned vendor=1+row*541,product=row==7?0x2428:row+21;
        const unsigned upstream=1+row%63;
        for(auto node:{&w.disk,&w.up}){
            s.put(*node,"Vendor ID",vendor);
            s.put(*node,"Device ID",product);
        }
        s.put(w.disk,"UID",0x0123000045600000ULL+row);
        s.put(w.disk,"Upstream Port Number",upstream);
        s.put(w.up,"Port Number",row);
        s.put(w.disk,"Max Port Number",63);
        if(row%2){
            s.put(w.disk,"Device Vendor ID",vendor);
            s.put(w.disk,"Device Model ID",product);
            s.put(w.disk,"Device Model Revision",row);
        }
        for(unsigned pass:{0,1}){
            s.attach(pass,pass==0);
            if(!pass)s.put(s.wrapper,"Port Number",upstream);
            w.expect(w.up,w.us,true);
            s.detach();q.p[s.index].m->dtChildren.clear();
        }
        FlowTest::next(q);
        assert(q.number("ASM078Offers")==2 && q.number("ASM080Writes")==1);
        assert(q.p[s.other].writes.empty());
        net.stop();
    });
    for(unsigned slot:{1,2})for(unsigned what=0;what<10;++what)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);config(s);
        Network net(s);net.start();
        auto &p=q.p[s.index];auto &w=s.w;
        offer(s,0,true);p.m->dtChildren.clear();
        unsigned reads=0;
        switch(what){
            case 0:s.put(w.disk,"Max Port Number",2);break;
            case 1:s.put(w.up,"Port Number",4);break; // adapter changed for an existing UID
            case 2:s.put(w.disk,"Vendor ID",10);s.put(w.up,"Vendor ID",10);break;
            case 3:s.put(w.disk,"UID",~uint64_t(0));break;
            case 4:s.put(w.disk,"UID",0);break;
            case 5:s.put(w.up,"Port Number",64);break;
            case 6:s.put(w.disk,"Upstream Port Number",0);break;
            case 7:s.put(w.disk,"Max Port Number",64);break;
            case 8:case 9:
                p.onRead080=[&](unsigned k){
                    if(k==0x90 && ++reads==3){
                        const auto key=what==8?tx:rx;
                        q.mask(key,false);q.mask(key,true);
                    }
                };break;
        }
        offer(s,1,false);p.onRead080={};
        if(what>=8)assert(reads==3);
        assert(p.writes.empty() && q.p[s.other].writes.empty());
        net.stop();
    });
    printf("046: %u cross-vendor storage and transition checks across all 63 adapter numbers.\n",checks-before);
}

static void replacement046(){
    using namespace CoexistTest046;
    auto before=checks;
    for(unsigned slot:{1,2})for(unsigned scenario=0;scenario<8;++scenario)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);config(s);
        auto &w=s.w;
        Network net(s);net.start();
        s.attach(0,true);w.expect(w.up,w.us,true);
        FlowTest::next(q);FlowTest::next(q);
        assert(!q.number("ASM046VacantOffer") && q.number("ASM046NetworkOffer")==1);
        s.detach();q.p[s.index].m->dtChildren.clear();
        if(scenario==1)w.lane.m->inactive=true;
        FlowTest::next(q);
        if(scenario!=2)FlowTest::next(q);
        assert(bool(q.number("ASM046VacantOffer"))==(scenario!=1 && scenario!=2));
        w.lane.m->inactive=false;
        s.attach(1,false);
        if(scenario!=3)w.peer.value=0xbcb00000000a4433ULL;
        for(auto n:{&w.disk,&w.up}){s.put(*n,"Vendor ID",0x8086);s.put(*n,"Device ID",0x1234);}
        if(scenario==4)q.bridge[s.index].m->children.push_back(&s.stray);
        if(scenario==5)w.disk.m->entry=4294970501ULL;
        if(scenario==6)q.p[s.index].config[0x9a]=8;
        if(scenario==7)q.p[s.index].m->props["IOPCIOnline"]=kOSBooleanTrue;
        w.expect(w.up,w.us,scenario==0);s.detach();
        assert(q.p[s.index].writes.size()==(scenario==0) && q.p[s.other].writes.empty());
        if(scenario==0){
            FlowTest::next(q);
            assert(q.number("ASM046NetworkOffer")==2 && q.number("ASM046VacantOffer")==1);
            w.peer.value+=1;offer(s,2,false); // Cannot reuse a previous vacancy.
        }
        net.stop();
    });
    printf("046: %u replacement scenarios with observed detach, new identity and no stale permission.\n",checks-before);
}
