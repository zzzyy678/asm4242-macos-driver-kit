// Replay the temporary attachment in probeCandidates and the separate
// attachment in startCandidate. Apple drivers are never executed.
static void rebind067(){
    using namespace PeerTest061;
    unsigned heldLive=0,missed=0,clean=0,refused=0,late=0;
    // Downstream tests cover ordinary protected activation and the sibling
    // of a selected port. Upstream tests have no active offer.
    for(unsigned slot:{1,2})for(unsigned kind=0;kind<4;++kind)
    for(unsigned scenario=0;scenario<=19;++scenario)exercise([&](Rack &q){
        auto &history=PortTrace037::log;
        const bool remote=kind>=2;
        const bool wrap=slot==2;
        const bool chosen=kind==1 || kind==3;
        HostTest056::Wiring w(q,chosen?slot:0);
        w.enter();
        if(chosen)w.expect(w.down[slot-1],w.dn,true);
        IOService &p=remote?w.up:w.down[chosen?2-slot:slot-1];
        IOService wrapper;
        if(remote && wrap){
            Model::link(wrapper,w.lane,4294971501ULL);
            wrapper.m->props={{"Port Number",&w.one},{"Adapter Type",&w.one}};
            w.disk.m->provider=&wrapper;
        }
        IOService *const leader=remote?&w.disk:&w.root;
        OSNumber &role=remote?w.us:w.dn;
        ASM4242PCIHold hold;
        hold.m->provider=&p;hold.m->props["Adapter Type"]=&role;
        hold.m->entry=4294971555ULL;
        p.m->children={&hold};
        const auto pending=requests;
        const auto reads=q.pci.reads;
        const auto writes=q.pci.writes;
        std::vector<uint32_t> map(std::begin(q.mem.words),std::end(q.mem.words));
        SInt32 score=4096;
        // The probe itself must have succeeded first.
        assert(hold.probe(&p,&score)==&hold && score==16384);
        assert(!hold.m->publications && !history.count());
        hold.m->provider=nullptr;p.m->children.clear();
        IOService fake;fake.m->entry=p.m->entry+100;fake.describe("IOThunderboltPort",0x88);
        fake.m->props=p.m->props;fake.m->provider=p.m->provider;
        IOService *target=&p;
        auto active=q.h.m->props,device=q.pci.m->props;
        switch(scenario){
        case 0:break;
        case 1:p.m->props.erase("Adapter Type");break;
        case 2:p.m->props["Adapter Type"]=&w.bad;break;
        case 3:hold.m->props.erase("Adapter Type");break;
        case 4:hold.m->props["Adapter Type"]=&w.bad;break;
        case 5:q.h.m->props.erase("Hardware Owner");break;
        case 6:q.pci.m->props.erase("ASMNativeReady");break;
        case 7:q.h.m->props.erase("CFBundleIdentifier");break;
        case 8:q.pci.m->props["Stage2_CM_Mode"]=kOSBooleanTrue;break;
        case 9:q.pci.m->props.erase("acpi-path");break;
        case 10:q.h.m->props.erase("ASMPCIProfile");break;
        case 11:p.m->inactive=true;break;
        case 12:hold.m->inactive=true;break;
        case 13:leader->m->inactive=true;break;
        case 14:p.m->provider=nullptr;break;
        case 15:hold.m->startFails=true;break;
        case 16:target=&fake;break;
        case 17:leader->m->entry+=52;break;
        case 18:q.controller.m->entry+=51;break;
        case 19:p.m->entry+=53;break;
        }
        target->m->children={&hold};hold.m->provider=target;
        const bool ok=hold.start(target);
        if(ok){
            assert(hold.m->counters.at("ASMPCIHoldActive")==role.value && hold.m->publications==1);
            assert(history.count()==1 && history.prefix(1)==1);
        }else assert(!hold.m->publications && !history.count());
        if(!scenario){assert(ok && !history.corrupt());++clean;}
        else if(scenario<=10){
            if(ok)++heldLive;else ++missed;
#ifndef CONTROL067
            assert(ok);
            if(hold.m->counters.count("ASM067ReattachedHold")){
                assert(history.corrupt() && hold.m->counters.at("ASM067ReattachedHold")==role.value);
            }
#endif
        }else if(scenario<=15){assert(!ok);++refused;}
        else {
            if(ok)++late;
#ifndef CONTROL067
            assert(!ok);
#endif
        }
        if(ok){
#ifndef CONTROL067
            assert(!hold.start(target));
#endif
            hold.stop(target);
        }
        hold.m->provider=nullptr;target->m->children.clear();
        q.h.m->props=active;q.pci.m->props=device;
        if(scenario==18)q.controller.m->entry-=51;
        assert(pending==requests && reads==q.pci.reads && writes==q.pci.writes &&
               !memcmp(map.data(),q.mem.words,sizeof(q.mem.words)));
        w.unchanged();
    });
    unsigned hostReleased=0,refusedPeer=0;
    for(unsigned slot:{1,2})for(unsigned action=0;action<5;++action){
        exercise([&](Rack &q){
            HostTest056::Wiring w(q,slot);
            w.enter();
            auto &log=PortTrace037::log;
            auto &p=w.down[slot-1];
            if(action==0)log.mark();
            if(action==1)log.exhausted=1;
            if(action==2)p.m->copyHook=[&](const char *key){if(!strcmp(key,"PCI Function"))log.mark();};
            if(action>=3){
                auto &other=w.down[2-slot];
                ASM4242PCIHold otherHold;
                otherHold.m->entry=4294971234ULL;otherHold.m->provider=&other;
                otherHold.m->props["Adapter Type"]=&w.dn;
                SInt32 score=0;
                assert(otherHold.probe(&other,&score)==&otherHold);
                otherHold.m->provider=nullptr;
                other.m->props.erase("Adapter Type");
                if(action==4)otherHold.m->loseNumber="ASM067ReattachedHold";
                otherHold.m->provider=&other;
                const bool kept=otherHold.start(&other);
#ifdef CONTROL067
                assert(!kept);
#else
                assert(kept && log.corrupt() && otherHold.m->publications==1);
                assert(otherHold.m->counters.count("ASM067ReattachedHold")==unsigned(action==3));
                assert(!otherHold.start(&other));
                otherHold.stop(&other);
#endif
            }
#ifdef CONTROL067
            w.expect(p,w.dn,true);++hostReleased;
#else
            w.expect(p,w.dn,false);w.expect(p,w.dn,false);
#endif
            p.m->copyHook=nullptr;
        });
        for(unsigned attempt:{0,1})exercise([&](Rack &q){
            Scene s(q,slot);
            if(attempt){s.issue(Connect);s.attach(0,true);s.probe(true,Offered,0);s.detach();}
            s.issue(attempt?Reconnect:Connect);
            s.attach(attempt,slot==1);
            // Force corruption at an actual, known point in either snapshot.
            auto &log=PortTrace037::log;
            auto &p=q.p[1];bool fired=false;
            if(action==0){log.mark();fired=true;}
            else p.m->snapshotHook=[&](unsigned hit){
                if(hit==(attempt*3+(action>2?3:2))){
                    fired=true;
                    if(action%2==1)log.mark();else log.exhausted=1;
                }
            };
            s.probe(false,Refused,attempt);
            assert(fired && (log.corrupt() || log.lost()));p.m->snapshotHook=nullptr;++refusedPeer;
        });
    }
    printf("067: pending host offers accepted after fault %u/10; armed upstream offers refused %u/20.\n",hostReleased,refusedPeer);
    printf("067: same object metadata cases %u held %u missed, healthy %u, unavailable %u declined, changed identity %u claimed.\n",
           heldLive,missed,clean,refused,late);
}
