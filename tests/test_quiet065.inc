// Control build and revised driver use the same mock getter counters.
// Do not emulate a successful Apple match or any PCI hardware effect.
static void testQuiet065(){
    using PeerTest061::Scene;
    using namespace PeerOffer060;
    unsigned total=0,observed=0,denied=0;
    for(unsigned slot:{1,2})for(bool wrapper:{false,true}){
        exercise([&](Rack &q){
            Scene s(q,slot);
            for(auto &p:q.p){
                assert(!p.m->linkGetters && !p.m->slotGetters && !p.m->tables);
            }
            s.issue(Connect);s.attach(0,wrapper);s.probe(true,Offered,0);
            s.detach();s.issue(Reconnect);s.attach(1,!wrapper);s.probe(true,Offered,1);
            for(auto &p:q.p){
#ifdef LEGACY065
                assert(!p.m->tables && p.m->linkGetters==8 && p.m->slotGetters==8);
#else
                assert(p.m->tables==6 && !p.m->linkGetters && !p.m->slotGetters);
#endif
                observed+=p.m->linkGetters;
                total+=p.m->tables;
            }
            assert(!tables065);
        });
#ifndef LEGACY065
        for(unsigned attempt:{0,1})for(unsigned target:{0,1})
        for(unsigned phase:{1,2,3})for(unsigned fault=0;fault<17;++fault){
            exercise([&](Rack &q){
                Scene s(q,slot);
                if(attempt){
                    s.issue(Connect);s.attach(0,wrapper);s.probe(true,Offered,0);s.detach();
                    s.token.value=q.number("ASM061AAt");
                }
                auto &p=q.p[target];
                const unsigned expected=attempt*3+phase;
                bool injected=false;
                p.m->snapshotHook=[&](unsigned hit){
                    if(hit!=expected)return;
                    injected=true;
                    switch(fault){
                        case 0:p.m->failCopy=true;break;
                        case 1:p.m->props["IOPCIExpressLinkStatus"]=kOSBooleanTrue;break;
                        case 2:p.m->props.erase("IOPCIExpressSlotStatus");break;
                        case 3:s.put(p,"IOPCIExpressSlotStatus",64);break;
                        case 4:s.put(p,"IOPCIExpressLinkStatus",0x3011);break;
                        case 5:p.m->props.erase("IOPCIConfigured");break;
                        case 6:p.m->props.erase("IOPCIResourced");break;
                        case 7:p.m->props.erase("IOPCITunnelLinkChange");break;
                        case 8:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
                        case 9:p.m->props["IOPCITunnelBootDefer"]=kOSBooleanTrue;break;
                        case 10:p.m->props["Terminate Reason"]=kOSBooleanTrue;break;
                        case 11:p.m->props["assigned-addresses"]=kOSBooleanTrue;break;
                        case 12:p.m->inactive=true;break;
                        case 13:p.m->busy=1;break;
                        case 14:p.m->power=0;break;
                        case 15:p.m->props.erase("IOPCIExpressLinkStatus");break;
                        case 16:s.put(p,"IOPCIExpressLinkStatus",~U(0));break;
                    }
                };
                if(phase==1){
                    assert(s.admin(attempt?Scene::again:Scene::connect,&s.token)==kIOReturnNotReady);
                }else{
                    s.issue(attempt?Reconnect:Connect);s.attach(attempt,wrapper);
                    s.probe(false,Refused,attempt);
                }
                assert(injected && !tables065);
                p.m->snapshotHook=nullptr;
                for(auto &bridge:q.p)assert(!bridge.m->linkGetters && !bridge.m->slotGetters);
                ++denied;
            });
        }
        exercise([&](Rack &q){
            Scene s(q,slot);
            for(auto key:{"ASMInspectEnclosure0311","ASMConnectEnclosure0311","ASMReconnectEnclosure0311"})
                assert(s.admin(key,&s.token)==kIOReturnBadArgument);
            for(auto key:{"ASMPollWake0311","ASMHostOne0311","ASMHostTwo0311"})
                assert(s.admin(key,kOSBooleanTrue)==kIOReturnBadArgument);
            assert(!q.number("ASM061AState") && !q.number("ASM061BState"));
        });
#endif
    }
    assert(!tables065);
    printf("065: %u dispatching link getters, %u property table snapshots, %u faults held.\n",observed,total,denied);
}
