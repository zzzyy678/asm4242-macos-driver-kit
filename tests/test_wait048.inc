// The same delayed callback used on hardware, with simulated time and ACPI.
static void waitTests048(){
    using early038::Lab;
    auto tick=[](){
        assert(work048 && pending048 && pending048<=nowNS+2000000000ULL);
        if(pending048>nowNS)nowNS=pending048;
        pending048=0;
        work048->cb(work048->obj,work048);
    };
    auto test=[](Lab &e){
        e.prep.m->props["ASMNativeProfile"]=e.q.fabric.object<OSString>("poll040");
        e.started=e.prep.start(&e.nhi);
        assert(e.fw.commands.empty() && !e.nhi.m->publications && !e.nhi.getProperty("TBTFlags"));
    };
    auto idle=[](Lab &e){
        assert(!e.nhi.m->publications && !e.nhi.getProperty("ASMNativeReady") &&
               !e.nhi.getProperty("TBTFlags") && !e.nhi.mappings && !e.nhi.writes.size());
        for(auto p:e.q.fabric.dev)assert(p->writes.empty());
    };
    auto detach=[](Lab &e,unsigned side){
        auto &p=e.q.p[side];
        p.m->props.erase("IOPCIOnline");p.m->dtChildren.clear();
        e.q.bridge[side].m->children.clear();
        p.config[8]=0x06040001;p.config[0x70]=1;p.config[0x80]=16;
        p.config[0x82]=0x162;p.config[0x8c]=Scope038::board053[4+side].link;
        p.config[0x94]=0x40060;p.config[0x90]=0xc10;p.config[0x92]=0x1011;
        p.config[0x9a]=0;p.config[0x74]=0;
    };
    auto stop=[](Lab &e){e.prep.stop(&e.nhi);e.started=false;};
    {
        Lab e;
        e.prep.m->props["ASMNativeProfile"]=e.q.fabric.object<OSString>("poll040");
        e.started=e.prep.start(&e.nhi);
        assert(e.started && work048 && e.nhi.m->publications==1 && e.fw.commands.size()==2);
        replay048::inject(e,1,replay048::Attached);
        tick();
        assert(e.prep.getProperty("ASM048AttachedWitness") &&
               e.prep.m->counters["ASM048AttachedMask"]==2 &&
               e.prep.m->texts["ASM048WaitState"]=="attached-monitoring");
        detach(e,1);tick();tick();tick();
        assert(!work048 && e.prep.m->texts["ASM048WaitState"]=="attached-departed" &&
               e.prep.getProperty("ASM048Departed") && e.prep.getProperty("ASM048Bridges"));
        if(work048){stop(e);tick();}
    }
    for(unsigned mask:{1u,2u,3u}){
        Lab e;
        for(unsigned i=0;i<2;++i)if(mask&(1u<<i))replay048::inject(e,i,replay048::Attached);
        bool published=false;
        duringPublish038=[&]{
            assert(e.nhi.getProperty("TBTFlags") && e.nhi.getProperty("ASMNativeReady")==kOSBooleanTrue);
            assert(e.prep.getProperty("ASM048AttachedWitness") && e.prep.m->counters["ASM048AttachedMask"]==mask);
            published=true;
        };
        test(e);
        tick();tick();
        assert(e.prep.m->texts["ASM048WaitState"]=="attached" && e.fw.commands.empty());
        tick();
        assert(work048 && e.fw.commands.size()==2 && e.nhi.m->publications==1);
        assert(published);duringPublish038=nullptr;
        assert(e.prep.m->texts["ASM048WaitState"]=="attached-monitoring" &&
               e.prep.getProperty("ASM048AttachedWitness") &&
               e.nhi.getProperty("ASMNativeReady")==kOSBooleanTrue && e.nhi.getProperty("TBTFlags"));
        Poll029::Reservation reservation{};
        assert(reservation.validate(&e.nhi) && reservation.attachedMask()==mask && reservation.attachedMatches(&e.nhi));
        stop(e);tick();
    }
    {
        Lab e;replay048::inject(e,1,replay048::Attached);test(e);tick();tick();tick();
        assert(work048 && e.prep.m->texts["ASM048WaitState"]=="attached-monitoring");
        detach(e,1);tick();assert(work048);tick();assert(work048);tick();
        assert(!work048 && e.prep.m->texts["ASM048WaitState"]=="attached-departed");
        assert(!e.prep.getProperty("ASM048AttachedWitness") && e.prep.m->counters["ASM048AttachedMask"]==2 &&
               e.prep.getProperty("ASM048Departed") && e.prep.getProperty("ASM048Bridges"));
        Poll029::Reservation reservation{};
        assert(reservation.validate(&e.nhi) && reservation.departed048()==2 && reservation.attachedMask()==0);
        assert(e.nhi.writes.empty() && !e.nhi.mappings && e.q.p[1].writes.empty());
    }
    {
        Lab e;replay048::inject(e,1,replay048::Attached);test(e);tick();tick();tick();
        assert(e.prep.m->texts["ASM048WaitState"]=="attached-monitoring" && work048);
        e.nhi.owner=&e.q.ctl;tick();
        assert(work048 && e.fw.commands.size()==2 && e.prep.m->texts["ASM048WaitState"]=="attached-monitoring");
        e.nhi.owner=nullptr;tick();
        assert(work048 && e.fw.commands.size()==2 && e.nhi.m->publications==1 &&
               e.prep.m->texts["ASM048WaitState"]=="attached-monitoring");
        stop(e);tick();
    }
    // Closed-provider preparation must not expose a half-written departure.
    for(unsigned fault=0;fault<4;++fault){
        Lab e;replay048::inject(e,1,replay048::Attached);test(e);tick();tick();tick();
        detach(e,1);
        if(fault==0)propertyFail038="ASM048Bridges";
        if(fault==1)propertyFail038="ASM048Departed";
        if(fault==2)e.q.p[1].config[0x9a]=0x40;
        tick();tick();
        if(fault==3){
            e.q.bus.m->badIterator=gIOServicePlane;tick();e.q.bus.m->badIterator=0;
        }else tick();
        assert(work048 && e.prep.getProperty("ASM048AttachedWitness") &&
               !e.prep.getProperty("ASM048Bridges") && !e.prep.getProperty("ASM048Departed"));
        propertyFail038.clear();
        if(fault==2){
            for(unsigned k=0;k<88;++k)tick();
            assert(!work048 && e.prep.m->texts["ASM048WaitState"]=="attached-departure-refused");
        }else{
            tick();tick();assert(work048 && e.prep.getProperty("ASM048AttachedWitness"));tick();
            assert(!work048 && !e.prep.getProperty("ASM048AttachedWitness") &&
                   e.prep.getProperty("ASM048Bridges") && e.prep.getProperty("ASM048Departed"));
        }
        assert(e.fw.commands.size()==2 && e.nhi.m->publications==1 && e.q.p[1].writes.empty());
    }
    for(unsigned mask:{1u,2u,3u})for(bool late:{false,true})for(unsigned fault=0;fault<14;++fault){
        if(fault && mask==3)continue;
        Lab e;
        auto &q=e.q;
        for(unsigned i=0;i<2;++i)if(mask&(1u<<i)){
            auto node=replay048::inject(e,i,replay048::Attached);
            node->m->props["device-id"]=q.fabric.word(i?0:0x1001);
            q.p[i].config[0x92]=0x3011;
            q.p[i].config[0x9a]=0x40;
        }
        test(e);tick();tick();tick();
        assert(e.nhi.m->publications==1 && e.fw.commands.size()==2);
        q.pci.m->children.push_back(&q.h);
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        PeerTest061::Scene scene(q,mask==1?2:1,0,mask,fault,late);
        for(auto &p:q.p)assert(p.writes.empty());
        if(fault){stop(e);tick();continue;}
        assert(q.number("ASM048BootOffered")==mask && !q.number("ASM048BootReason1") && !q.number("ASM048BootReason2"));
        assert(q.number("ASM048BootTunnels")==mask && !q.number("ASMEmptyTunnels") &&
               q.number("ASM078State")==1 && !q.number("ASM078Reason"));
        for(auto &p:q.p)assert(!p.m->linkGetters && !p.m->slotGetters && p.writes.empty());
        if(mask!=3){
            // Simulate an arrival newer than the already published boot router.
            scene.attach(100,true);
            scene.w.expect(scene.w.up,scene.w.us,true);
            scene.detach();
        }
        stop(e);tick();
    }
    // Keep the HAL open across ejection, physical disappearance and a
    // fresh upstream match. Exercise the actual policy, not a new Reservation.
    enum Replug { Same, Fast, Different, Enabled, CleanCache, Repeat, WithNetwork,
        WithBootSibling, BothGone, BothReplug, InterruptedThenClean,
        L1, L1Enabled, L1Alternate, L1Repeat, ChangedTooSoon, OneSample, Interrupted, OldRouter, MutatedUID, StillOnline,
        OldDT, OldBridgeChild, WrongBridge, WrongParent, Busy, BadLink, BadSlot,
        Power, BadControl, BadStamp, LostPath, LateOnline, LateOwner, LateSibling,
        BadReadback, NoRouter, NoL1Policy, InvalidL1Policy, L0s, BothASPM, L1Readback,
        L1LatePolicy, L1LateControl, L1BusySlot, Cases };
    unsigned runs=0;
    for(unsigned i:{0u,1u})for(unsigned scenario=0;scenario<Cases;++scenario){
        ++runs;
        Lab e;auto &q=e.q;
        const unsigned bit=1u<<i;
        const bool dual=scenario==WithBootSibling || scenario==BothGone ||
                        scenario==BothReplug || scenario==LateSibling;
        const unsigned mask=dual?3:bit;
        for(unsigned j=0;j<2;++j)if(mask&(1u<<j)){
            replay048::inject(e,j,replay048::Attached);
            q.p[j].config[0x92]=0x3011;q.p[j].config[0x9a]=0x40;
        }
        auto &port=q.p[i];
        auto &other=q.p[1-i];
        auto old=port.m->dtChildren.at(0);
        test(e);tick();tick();tick();
        q.pci.m->children.push_back(&q.h);
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        PeerTest061::Scene scene(q,i+1,0,mask,0,i==1);
        auto witness=dynamic_cast<OSData *>(e.prep.getProperty("ASM048AttachedWitness"));
        assert(witness && q.pci.isOpen(&q.h));
        const auto initial=witness->payload;
        const auto before=port.reads,otherBefore=other.reads;
        tick();FlowTest::next(q);FlowTest::next(q); // Eject alone keeps the router and endpoint.
        assert(!q.number("ASM048BootVacant") && !q.number("ASM048BootReprobed"));
        Pair047::Box next(scene,i+1,0x1234,0x7100+i);
        const bool change=scenario==L1Alternate || scenario==Different || scenario==ChangedTooSoon ||
            scenario==OneSample || scenario==Interrupted || scenario==InterruptedThenClean;
        if(!change){
            next.uid=0x1234000000000030ULL+i;
            scene.put(next.router,"UID",next.uid);scene.put(next.port,"Port Number",3);
            memcpy(next.guid.payload.data(),&next.uid,8);
        }else{
            for(auto obj:{&next.router,&next.port})scene.put(*obj,"Vendor ID",0x8086);
        }
        scene.lane(2*i+1).m->children.clear();
        // A missing router alone never certifies departure while PCI is live.
        FlowTest::next(q);FlowTest::next(q);
        assert(!q.number("ASM048BootVacant"));
        detach(e,i);
        if(scenario==BothGone){
            scene.lane(2*(1-i)+1).m->children.clear();detach(e,1-i);
        }
        const bool gap=scenario!=Fast && scenario!=ChangedTooSoon;
        if(gap){
            FlowTest::next(q);tick();
            assert(!q.number("ASM048BootVacant"));
            if(!dual)assert(!work048 && e.prep.m->texts["ASM048WaitState"]=="attached-gone-open");
            if(scenario==Interrupted || scenario==InterruptedThenClean){
                port.m->dtChildren={old};FlowTest::next(q);port.m->dtChildren.clear();
                FlowTest::next(q);assert(!q.number("ASM048BootVacant"));
            }
            if(scenario!=OneSample && scenario!=Interrupted)FlowTest::next(q);
        }
        const unsigned empty=!gap || scenario==OneSample || scenario==Interrupted?0:
            scenario==BothGone?3:bit;
        assert(q.number("ASM048BootVacant")==empty && q.pci.isOpen(&q.h));
        assert(port.reads==before && other.reads==otherBefore && port.writes.empty() && other.writes.empty());
        const bool l1=(scenario>=L1 && scenario<=L1Repeat) || scenario>=NoL1Policy;
        if(l1){
            port.config[0x90]=scenario==L1Enabled?0xc02:0xc12;
            if(scenario!=NoL1Policy)port.m->props["IOPCITunnelL1Enable"]=kOSBooleanTrue;
        }
        unsigned reads=0;
        switch(scenario){
            case InvalidL1Policy:scene.put(port,"IOPCITunnelL1Enable",1);break;
            case L0s:port.config[0x90]=0xc11;break;
            case BothASPM:port.config[0x90]=0xc13;break;
            case L1BusySlot:port.config[0x9a]=0x108;break;
            case L1Readback:port.onWrite=[&](uint16_t){port.config[0x90]=0xc00;};break;
            case L1LatePolicy:case L1LateControl:
                port.onRead080=[&](unsigned reg){
                    if(reg!=0x90 || ++reads!=4)return;
                    if(scenario==L1LatePolicy)port.m->props.erase("IOPCITunnelL1Enable");
                    else port.config[0x90]=0xc10;
                };break;
            case Enabled:port.config[0x90]=0xc00;break;
            case CleanCache:scene.put(port,"IOPCIExpressSlotStatus",0);
                scene.put(port,"IOPCIExpressLinkStatus",0x1011);break;
            case OldRouter:next.router.m->copyHook=[&](const char *){next.router.m->entry=scene.bootRouter[i].m->entry;};break;
            case MutatedUID:scene.put(next.port,"Port Number",4);break;
            case StillOnline:port.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case OldDT:port.m->dtChildren={old};break;
            case OldBridgeChild:q.bridge[i].m->children={old};break;
            case WrongBridge:q.bridge[i].m->entry+=0x110;break;
            case WrongParent:port.m->dtParent=q.fabric.dev[2];break;
            case Busy:port.m->busy=1;break;
            case BadLink:port.config[0x92]=0x3011;break;
            case BadSlot:port.config[0x9a]=0x40;break;
            case Power:port.config[0x74]=3;break;
            case BadControl:port.config[0x90]=0xc50;break;
            case BadStamp:witness->payload[0]^=1;break;
            case LostPath:port.m->props.erase("Thunderbolt Path");break;
            case LateOnline:case LateOwner:case LateSibling:
                port.onRead080=[&](unsigned reg){
                    if(reg!=0x90 || ++reads!=7)return;
                    if(scenario==LateOnline)port.m->props["IOPCIOnline"]=kOSBooleanTrue;
                    if(scenario==LateOwner)q.pci.owner=&q.ctl;
                    if(scenario==LateSibling)other.m->dtChildren.clear();
                };break;
            case BadReadback:port.onWrite=[&](uint16_t){port.config[0x90]=0xc10;};break;
        }
        const bool allow=scenario<ChangedTooSoon;
        if(scenario==WithNetwork){
            CoexistTest046::Network network(scene);network.start();
            next.probe(1,false,true);next.online();FlowTest::next(q);
            assert(q.number("ASM046NetworkOffer")==1);network.stop();
        }else if(scenario==NoRouter){
            // A USB-only enumeration cannot manufacture a PCIe request.
            for(unsigned k=0;k<8;++k)FlowTest::next(q);
            assert(!q.number("ASM078Offers") && q.number("ASM078State")==1 && port.reads==before);
        }else{
            next.probe(1,i==0,allow);
            if(scenario==LateOwner)q.pci.owner=&q.h;
            if(allow)next.online();
            FlowTest::next(q);
        }
        if(scenario==LateOnline || scenario==LateOwner || scenario==LateSibling)assert(reads>=7);
        port.onRead080={};port.onWrite={};next.router.m->copyHook={};
        const bool enabled=scenario==Enabled || scenario==L1Enabled;
        const unsigned writes=unsigned((allow && !enabled) || scenario==BadReadback || scenario==L1Readback);
        if(l1){
            assert(q.number("ASM048ProbePort")==i+1);
            assert(q.number("ASM048ProbeControl")==unsigned(scenario==L1Enabled?0xc02:
                scenario==L0s?0xc11:scenario==BothASPM?0xc13:0xc12));
            if(writes)assert(port.writes[0]==0xc02 && q.number("ASM080Before")==0xc12);
            if(scenario==L1LatePolicy || scenario==L1LateControl)assert(reads>=4);
            if(scenario==L1Readback)assert(q.number("ASM080Result")==6 && q.number("ASM080After")==0xc00);
        }
        assert(q.number("ASM080Writes")==writes && port.writes.size()==writes && other.writes.empty());
        if(scenario!=BothGone)assert(other.reads==otherBefore);
        assert(q.number("ASM048BootReprobed")==unsigned(allow?bit:0));
        assert(q.number(i?"ASM048BootProbes2":"ASM048BootProbes1")==unsigned(scenario!=NoRouter));
        assert(!q.number(i?"ASM048BootProbes1":"ASM048BootProbes2"));
        assert(q.number("ASM078Offers")==unsigned(allow) && q.number("ASM048BootOffered")==mask);
        if(allow){
            assert(q.number("ASM078State")==1 && port.config[0x90]==unsigned(l1?0xc02:0xc00));
            assert(q.number("ASM080Result")==unsigned(enabled?2:5));
            if(scenario==Repeat || scenario==L1Repeat){
                for(unsigned seq=2;seq<=5;++seq){
                    next.detach();FlowTest::next(q);FlowTest::next(q);
                    if(l1)port.config[0x90]=0xc12;
                    next.probe(seq,seq%2,true);next.online();FlowTest::next(q);
                    if(l1)assert(port.config[0x90]==0xc02 && q.number("ASM080After")==0xc02);
                    assert(q.number("ASM078Offers")==seq && q.number("ASM080Writes")==seq);
                    assert(q.number(i?"ASM048BootProbes2":"ASM048BootProbes1")==seq);
                }
            }
            if(scenario==BothReplug){
                scene.lane(2*(1-i)+1).m->children.clear();detach(e,1-i);
                FlowTest::next(q);FlowTest::next(q);
                Pair047::Box b(scene,2-i,0x8086,0x2456);
                other.config[0x90]=0xc10;
                const auto saved=port.reads;
                b.probe(2,false,true);b.online();FlowTest::next(q);
                assert(q.number("ASM048BootReprobed")==3 && q.number("ASM047DualOffer")==2);
                assert(port.reads==saved && port.writes.size()==1 && other.writes.size()==1);
                b.detach();
            }
            next.detach();
        }else if(scenario!=NoRouter)assert(q.number("ASM078State")&4);
        if(scenario==BadReadback)assert(q.number("ASM080Result")==6);
        if(scenario!=BadStamp)assert(initial==witness->payload);
        assert(!e.prep.getProperty("ASM048Departed") && !e.prep.getProperty("ASM048Bridges"));
        assert(e.fw.commands.size()==2 && e.nhi.m->publications==1);
        stop(e);if(work048)tick();
    }
    printf("048 live replug: %u open-HAL cases, both sockets, fast and repeated probes, sibling and refusal checks.\n",runs);
    puts("048 boot tunnel: simulated two-plane handoff through HAL open, automatic wake, dual baseline and sibling probe passed.");
    unsigned attachedFaults=0;
    for(unsigned fault=0;fault<14;++fault){
        Lab e;
        auto *endpoint=replay048::inject(e,1,replay048::Attached);
        test(e);tick();tick();
        assert(e.prep.m->texts["ASM048WaitState"]=="attached");
        unsigned hits=0;
        switch(fault){
            case 0:e.fw.onRequest=[&]{endpoint->m->entry++;};break;
            case 1:e.fw.onRequest=[&]{e.q.p[1].m->dtChildren.clear();};break;
            case 2:e.fw.onRequest=[&]{e.q.p[1].m->props.erase("IOPCIOnline");};break;
            case 3:e.fw.onRequest=[&]{e.q.p[1].m->props["IOPCIExpressLinkStatus"]=e.q.fabric.object<OSNumber>(0x1011);};break;
            case 4:e.fw.onRequest=[&]{e.q.bridge[1].m->children.clear();};break;
            case 5:e.fw.onRequest=[&]{endpoint->m->props["device-id"]=e.q.fabric.word(0x2464);};break;
            case 6:e.fw.onRequest=[&]{if(++hits==2)endpoint->m->props["revision-id"]=e.q.fabric.word(2);};break;
            case 7:onSleep038=[&]{endpoint->m->props["class-code"]=e.q.fabric.word(0x00060401);};break;
            case 8:denyStamp038=true;break;
            case 9:propertyFail038="ASM040Placeholders";break;
            case 10:propertyFail038="ASM048AttachedWitness";break;
            case 11:e.prep.m->loseNumber="ASM048AttachedMask";break;
            case 12:propertyFail038="TBTFlags";break;
            case 13:propertyFail038="ASMNativeReady";break;
        }
        tick();idle(e);
        assert(!work048 && e.nhi.m->publications==0 && !e.nhi.getProperty("TBTFlags") &&
               !e.nhi.getProperty("ASMNativeReady") && e.nhi.writes.empty() && e.nhi.mappings==0);
        const unsigned expected=(fault<=5)?1:(fault>=6)?2:0;
        assert(e.fw.commands.size()==expected && e.prep.m->refs==1);
        if(fault<8)assert(e.prep.m->texts.count("ASM048AttachedFailure"));
        e.fw.onRequest={};onSleep038=nullptr;propertyFail038.clear();denyStamp038=false;
        ++attachedFaults;
    }
    printf("048 attached preparation: %u M625/topology/property fault cases refused before HAL registration.\n",attachedFaults);
    unsigned count=0;
    for(unsigned mask:{1,2,3})for(unsigned fault=0;fault<35;++fault){
        Lab e;
        unsigned j=mask==1?0:1;
        auto &p=e.q.p[j];
        for(unsigned i=0;i<2;++i)if(mask&(1u<<i))replay048::inject(e,i,replay048::Attached);
        ++count;
        fail078=fault==1;
        e.prep.m->startFails=fault==2;
        test(e);
        fail078=false;
        if(fault==1 || fault==2){assert(!e.started && !work048);continue;}
        assert(e.started && work048 && e.prep.m->refs==2);
        if(fault==3){p.m->dtChildren.clear();for(unsigned i=0;i<91;++i)tick();
            assert(!work048 && e.prep.m->texts["ASM048WaitState"]=="unverified");idle(e);continue;}
        tick();tick();
        assert(e.prep.m->counters["ASM048WaitMask"]==mask);
        if(mask==3){detach(e,0);tick();tick();tick();}
        idle(e);assert(e.fw.commands.empty() && !e.nhi.reads && !p.reads);
        if(fault<=7 && fault){
            if(fault==4)stop(e);
            if(fault==5)p.m->dtChildren.at(0)->m->entry++;
            if(fault==6)e.prep.m->inactive=true;
            if(fault==7)e.prep.m->otherParent=&e.q.p[0];
            tick();idle(e);assert(!work048 && e.fw.commands.empty());continue;
        }
        detach(e,j);
        if(fault==14)e.q.bridge[j].m->entry+=0x100;
        switch(fault){
            case 8:p.config[0x92]=0x3011;break;
            case 9:p.config[0x9a]=0x40;break;
            case 10:p.config[0x74]=3;break;
            case 11:p.config[0x90]=0xc50;break;
            case 12:p.m->busy=1;break;
            case 13:p.m->dtParent=e.q.fabric.dev[2];break;
            case 14:break;
            case 15:e.q.fabric.dev[3]->m->entry++;break;
            case 16:e.q.bridge[j].m->children={&e.prep};break;
            case 17:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case 18:p.m->props["Thunderbolt Entry ID"]=kOSBooleanTrue;break;
            case 19:p.config[0]=0xffffffff;break;
            case 20:tick();p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case 21:e.fw.onRequest=[&]{stop(e);};break;
            case 22:e.fw.onRequest=[&]{p.config[0x9a]=64;};break;
            case 23:onSleep038=[&]{stop(e);};break;
            case 24:onSleep038=[&]{p.m->props["IOPCIOnline"]=kOSBooleanTrue;};break;
            case 25:propertyFail038="ASM048Departed";break;
            case 26:propertyFail038="ASM048Bridges";break;
            case 27:propertyFail038="ASMNativeReady";break;
            case 28:e.fw.fail=1;break;
            case 29:p.config[0x90]=0xc00;break;
            case 30:p.m->props["IOPCIExpressLinkStatus"]=e.q.fabric.object<OSNumber>(0x1011);
                p.m->props["IOPCIExpressSlotStatus"]=e.q.fabric.object<OSNumber>(0);break;
            case 31:p.m->busy=1;tick();p.m->busy=0;break;
            case 32:p.m->children.clear();break;
            case 33:case 34:{
                unsigned target=p.m->tables+(fault==33?27:31);
                p.m->snapshotHook=[&,target](unsigned n){if(n==target)p.m->props["IOPCIOnline"]=kOSBooleanTrue;};
                break;
            }
        }
        if((fault>=8 && fault<=20 && fault!=14) || fault==32){
            for(unsigned i=0;work048 && i<91;++i)tick();
            idle(e);assert(e.fw.commands.empty());
            if(work048){stop(e);tick();}
        }else{
            tick();tick();idle(e);assert(e.fw.commands.empty());
            tick();
            if(fault>=21 && fault<=28){
                idle(e);
                assert(e.fw.commands.size()==((fault==21 || fault==22 || fault==28)?1:2));
            }else if(fault==33 || fault==34){
                idle(e);
                assert(e.fw.commands.size()==(fault==33?0:1));
                assert(e.nhi.m->publications==0);
            }else{
                assert(e.fw.commands.size()==2 && e.nhi.m->publications==1);
                assert(e.prep.m->texts["ASM048WaitState"]=="offered");
                Poll029::Reservation r{};
                assert(r.validate(&e.nhi) && r.departed048()==mask);
            }
        }
        assert(!work048 && e.prep.m->refs==1);
    }
    assert(!work048 && !pending048);
    printf("048d7: %u deferred preparation scenarios passed.\n",count);
}
