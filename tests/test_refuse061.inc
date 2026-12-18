// Negative tests reach the simulated driver's actual property and probe
// methods. Checking, declining and holding are distinct from Apple matching.
namespace Refuse061 {
using namespace PeerTest061;
namespace a=PeerOffer060;
using Scene=PeerTest061::Scene;
static unsigned wrong=0;
static void invalidHost(Scene &s,unsigned k){
    auto &q=s.q;auto &w=s.w;
    auto &p=q.p[s.index];auto &b=q.bridge[s.index];
    auto &d=w.down[s.index];auto &a=w.down[s.other];
    auto &e=s.stray;
    auto &hold=s.sibling;auto &apple=s.apple;
    auto &j=PortTrace037::log;
    auto &lane=s.lane(4);
    switch(k){
      case 0:s.put(d,"PCI Entry ID",12345);break;
      case 1:d.m->props.erase("PCI Path");break;
      case 2:s.text(d,"PCI Path",PeerScope061::forward061[s.other]);break;
      case 3:s.put(p,"Thunderbolt Entry ID",123);break;
      case 4:s.text(p,"Thunderbolt Path",PeerScope061::reverse061[s.other]);break;
      case 5:p.m->props.erase("Thunderbolt Path");break;
      case 6:s.put(a,"PCI Entry ID",123);break;
      case 7:s.text(q.p[s.other],"Thunderbolt Path",PeerScope061::reverse061[s.other]);break;
      case 8:s.put(d,"PCI Function",3);break;
      case 9:s.put(d,"PCI Device",s.other);break;
      case 10:d.m->children.push_back(&apple);break;
      case 11:apple.m->inactive=true;break;
      case 12:apple.m->name="ASM4242PCIHold";break;
      case 13:s.text(apple,"CFBundleIdentifier","invalid");break;
      case 14:apple.m->children.push_back(&e);e.m->provider=&apple;break;
      case 15:s.put(apple,"IOProbeScore",16384);break;
      case 16:s.put(apple,"ASMPCIHoldActive",2);break;
      case 17:hold.m->props.erase("ASMPCIHoldActive");break;
      case 18:s.put(hold,"IOProbeScore",4096);break;
      case 19:hold.m->inactive=true;break;
      case 20:a.m->children.clear();break;
      case 21:hold.m->entry++;break;
      case 22:apple.m->entry=hold.m->entry;break;
      case 23:d.m->entry++;break;
      case 24:lane.m->children={&e};e.m->provider=&lane;break;
      case 25:s.put(lane,"Dual-Link Port",4);break;
      case 26:s.put(w.lane,"Lane",2);break;
      case 27:s.text(w.lane,"Socket ID","3");break;
      case 28:s.put(w.lane,"Device ID",0xf001);break;
      case 29:s.put(w.root,"Max Port Number",12);break;
      case 30:w.root.m->children.pop_back();break;
      case 31:w.root.m->children.push_back(&w.lane);break;
      case 32:w.root.m->entry++;break;
      case 33:s.put(w.root,"UID",0x123);break;
      case 34:s.put(w.parent,"Port Number",6);break;
      case 35:q.controller.m->children.push_back(&e);e.m->provider=&q.controller;break;
      case 36:s.local.m->inactive=true;break;
      case 37:s.local.m->name="IOThunderboltXDomainLink";break;
      case 38:q.controller.m->children.pop_back();break;
      case 39:q.controller.m->entry++;break;
      case 40:q.pci.m->props.erase("TBTFlags");q.pci.m->props["Stage2_CM_Mode"]=kOSBooleanTrue;break;
      case 41:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
      case 42:p.m->props["IOPCITunnelBootDefer"]=kOSBooleanTrue;break;
      case 43:p.m->props["assigned-addresses"]=kOSBooleanTrue;break;
      case 44:p.m->props["Tunnel Endpoint GUID"]=kOSBooleanTrue;break;
      case 45:p.m->busy=1;break;
      case 46:b.m->power=0;break;
      case 47:b.m->children.push_back(&e);e.m->provider=&b;break;
      case 48:q.bridge[s.other].m->children.push_back(&e);e.m->provider=&q.bridge[s.other];break;
      case 49:p.m->children.push_back(&b);break;
      case 50:b.m->entry++;break;
      case 51:s.put(q.p[s.other],"IOPCIExpressSlotCapabilities",1);break;
      case 52:s.put(*q.fabric.dev[3],"IOPCIHPType",0x30);break;
      case 53:q.fabric.dev[3]->m->props.erase(Budget036::tag);break;
      case 54:q.fabric.dev[0]->m->props["PCI-Thunderbolt"]=kOSBooleanTrue;break;
      case 55:q.fabric.dev[1]->m->props.erase("ranges");break;
      case 56:q.fabric.dev[2]->m->entry++;break;
      case 57:q.fabric.dev[7]->m->props.erase("IOPCIConfigured");break;
      case 58:q.ids038.payload.at(1)^=1;break;
      case 59:q.prep038.m->inactive=true;break;
      case 60:q.pci.m->props.erase("assigned-addresses");break;
      case 61:q.bus.m->children.push_back(&p);break;
      case 62:j.mark();break;
      case 63:j.exhausted=1;break;
      case 64:j.rows[0].value[PortTrace037::Flags]^=1;break;
      case 65:j.rows[0].value[PortTrace037::Provider]++;break;
      case 66:j.rows[0].value[PortTrace037::Host]++;break;
      case 67:j.reserve();break;
      case 68:invalidate038=true;break;
      case 69:missingIterator038=true;break;
      case 70:static_cast<OSData *>(q.fabric.dev[0]->m->props.at("ranges"))->payload[15]^=1;break;
      case 71:static_cast<OSData *>(p.m->props.at("ranges"))->payload[22]^=1;break;
      case 72:q.pci.m->props["IOPCITunnelled"]=kOSBooleanTrue;break;
      case 73:a.m->entry=0;break;
      case 74:e.m->provider=&w.parent;w.parent.m->children.push_back(&e);break;
      case 75:d.m->props["Terminate Reason"]=kOSBooleanTrue;break;
      case 76:b.m->busy=1;break;
      case 77:s.put(w.root,"Depth",1);break;
      case 78:w.lane.m->entry=s.apple.m->entry;break;
      case 79:s.put(a,"Adapter Type",3);break;
      case 80:q.h.m->entry++;break;
      case 81:q.n.m->entry++;break;
      case 82:q.flag.flags^=1;break;
      case 83:q.pci.m->props.erase("TBTFlags");break;
      case 84:s.put(p,"IOPCIExpressSlotStatus",0x40);break;
      case 85:s.put(q.p[s.other],"IOPCIExpressLinkStatus",0x3001);break;
      case 86:q.p[s.other].m->props.erase("IOPCIExpressSlotStatus");break;
      case 87:p.m->props.erase("IOPCIExpressLinkStatus");break;
      default:assert(false);
    }
}
static void wrongPeer(Scene &s,unsigned k){
    auto &w=s.w;auto &p=w.up;auto &b=w.disk;auto &a=s.wrapper;
    auto &e=s.stray;
    switch(k){
      case 0:s.put(b,"UID",w.host.value);break;
      case 1:b.m->props.erase("UID");break;
      case 2:s.put(b,"Route String",s.slot==1?3:1);break;
      case 3:s.put(b,"Depth",2);break;
      case 4:s.put(b,"Upstream Port Number",2);break;
      case 5:s.put(b,"Vendor ID",0x1b21);break;
      case 6:s.put(b,"Device ID",0x2464);break;
      case 7:s.put(b,"Device Vendor ID",1);break;
      case 8:s.put(b,"Device Model ID",1);break;
      case 9:s.put(b,"Device Model Revision",1);break;
      case 10:s.put(p,"Port Number",1);break; // collision with the upstream lane
      case 11:s.put(p,"Device ID",0x2428);break;
      case 12:s.put(p,"Vendor ID",0x1b21);break;
      case 13:p.m->props["PCI Path"]=kOSBooleanTrue;break;
      case 14:p.m->props["PCI Entry ID"]=kOSBooleanTrue;break;
      case 15:p.m->props["Tunnel Endpoint GUID"]=kOSBooleanTrue;break;
      case 16:b.m->props["Terminate Reason"]=kOSBooleanTrue;break;
      case 17:p.m->entry=b.m->entry;break;
      case 18:b.m->entry=s.apple.m->entry;break;
      case 19:a.m->entry=w.lane.m->entry;break;
      case 20:p.m->entry=0;break;
      case 21:s.put(a,"Port Number",2);break;
      case 22:s.put(a,"Adapter Type",2);break;
      case 23:a.m->children.clear();break;
      case 24:w.lane.m->children.clear();break;
      case 25:b.m->children.clear();break;
      case 26:b.m->children.push_back(&p);break;
      case 27:b.m->children.push_back(&e);e.m->provider=&b;break;
      case 28:p.m->props["Terminate Reason"]=kOSBooleanTrue;break;
      case 29:w.lane.m->children.push_back(&a);break;
      case 30:s.put(w.lane,"Port Number",s.slot==1?3:1);break;
      case 31:Model::link(e,b,88109);e.m->props=p.m->props;s.put(e,"Port Number",1);b.m->children.push_back(&e);break;
      case 32:s.put(p,"Port Number",64);break;
      case 33:s.put(b,"Route String",0x100000000ULL+s.slot*2-1);break;
      case 34:a.m->entry=0;break;
      default:assert(false);
    }
}
#include "late061.inc"
static void run(){
    for(unsigned slot:{1,2}){
        late061(slot);
        // Each metadata error suppresses the ordinary controller match.
        // Retain the hold on our previously selected chain only. Changing
        // any of the four IDs must make this fallback ineligible.
        for(unsigned drift=0;drift<7;++drift)exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Connect);s.attach(0,slot==1);
            const auto host=q.h.m->props,props=q.pci.m->props;
            switch(drift){
                case 0:q.pci.m->props["Stage2_CM_Mode"]=kOSBooleanTrue;break;
                case 1:q.pci.m->props["IOPCITunnelID"]=kOSBooleanTrue;break;
                case 2:q.pci.m->props.erase("ASMNativeReady");break;
                case 3:q.pci.m->props.erase("acpi-path");break;
                case 4:q.h.m->props.erase("ASMPCIProfile");break;
                case 5:q.h.m->props.erase("Hardware Owner");break;
                case 6:q.h.m->props.erase("CFBundleIdentifier");break;
            }
            for(IO *node:std::array<IO *,4>{&q.controller,&q.n,&q.h,&q.pci}){
                auto old=node->m->entry;node->m->entry+=500;
                ASM4242PCIHold g;g.m->provider=&s.w.up;g.m->props["Adapter Type"]=&s.w.us;
                SInt32 score=333;
                assert(!g.probe(&s.w.up,&score) && score==333 && !g.start(&s.w.up));
                node->m->entry=old;++wrong;
            }
            s.w.expect(s.w.up,s.w.us,false);
            ASM4242PCIHold g;Model::claim(g,s.w.up,s.w.us,4294970701ULL);
            assert(g.m->counters.at("ASMPCIHoldActive")==0x100102);
            g.stop(&s.w.up);
            q.h.m->props=host;q.pci.m->props=props;
            nowNS+=1100000000;q.tick();
            assert(q.number("ASM061AClosed") && q.number("ASM061BClosed") &&
                   !q.number("ASM061APort") && !q.number("ASM061BPort"));
            s.w.expect(s.w.up,s.w.us,false);wrong+=2;
        });
        for(unsigned stop=0;stop<3;++stop)exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Connect);s.attach(0,false);
            q.off({0});q.off({paths});
            if(stop==0)q.h.lateSleep();
            if(stop==1)q.h.systemWillShutdown(1);
            if(stop==2)q.h.setPowerState(0,&q.h);
            s.hadRings=false;
            s.w.expect(s.w.up,s.w.us,false);
            assert(s.admin(Scene::connect,&s.token)!=kIOReturnSuccess);wrong+=2;
        });
        for(bool before:{true,false})for(unsigned k=0;k<88;++k)exercise([&](Rack &q){
            Scene s(q,slot);
            if(!before){s.issue(a::Connect);s.attach(0,true);}
            invalidHost(s,k);
            if(before){
                if(s.admin(Scene::connect,&s.token)==kIOReturnSuccess){
                    fprintf(stderr,"unexpected eligibility slot %u case %u\n",slot,k);assert(false);
                }
            }else{
                // Keep the claim if the scope changes after arming.
                s.w.expect(s.w.up,s.w.us,false);
            }
            invalidate038=false;missingIterator038=false;++wrong;
        });
        for(unsigned k=0;k<35;++k)exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Connect);s.attach(0,true);
            wrongPeer(s,k);
            s.w.expect(s.w.up,s.w.us,false);++wrong;
        });
        for(unsigned k=0;k<3;++k)exercise([&](Rack &q){
            Scene s(q,slot);
            auto key=k==0?Scene::connect:k==1?Scene::inspect:Scene::again;
            administrator=false;
            assert(s.admin(key,&s.token)==kIOReturnNotPrivileged);
            administrator=true;
            assert(s.admin(key,kOSBooleanTrue)==kIOReturnBadArgument);
            OSNumber zero{0},stale{s.token.value-1};
            assert(s.admin(key,&zero)==kIOReturnBadArgument);
            assert(s.admin(key,&stale)==kIOReturnNotReady);
            auto msg=q.d.m->props;
            q.d.m->props[Scene::connect]=&s.token;
            assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument);
            q.d.m->props=msg;
            assert(s.admin("ASMHostOne0310",kOSBooleanTrue)==kIOReturnBadArgument);
            assert(s.admin("ASMPollWake0310",kOSBooleanTrue)==kIOReturnBadArgument);
            wrong+=7;
        });
        exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Inspect);s.attach(0,false);
            s.probe(false,a::Observed,0);
            s.detach();
            OSNumber last{q.number("ASM061AAt")};
            assert(s.admin(Scene::again,&last)==kIOReturnNotReady);
            assert(s.admin(Scene::connect,&s.token)==kIOReturnNotReady);
            wrong+=2;
        });
        for(unsigned k=0;k<9;++k)exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Connect);s.attach(0,true);
            if(k==0)nowNS+=a::duration;
            if(k==1)q.ctl.m->inactive=true; // terminal: the owning control is no longer active
            if(k==2){q.off({0});q.on({0});}
            if(k==3){q.off({paths});q.on({paths});}
            if(k==4){q.on({1});}
            if(k==5)q.h.registerRead16(0);
            if(k==6){
                // Trace two consecutive probes in the same call stack.
                bool called=false;
                s.w.disk.m->copyHook=[&](const char *k2){
                    if(!called && !std::strcmp(k2,"Depth")){
                        called=true;
                        ASM4242PCIHold inner;SInt32 score=0;
                        inner.m->provider=&s.w.up;inner.m->props["Adapter Type"]=&s.w.us;
                        assert(inner.probe(&s.w.up,&score)==&inner && score==16384);
                    }
                };
                s.w.expect(s.w.up,s.w.us,false);assert(called);s.w.disk.m->copyHook=nullptr;
                ++wrong;return;
            }
            if(k==7){
                s.w.disk.m->copyHook=[](const char *name){if(!std::strcmp(name,"Depth"))nowNS+=a::duration;};
            }
            if(k==8){s.w.disk.m->copyHook=[&](const char *name){if(!std::strcmp(name,"UID"))s.w.lane.m->inactive=true;};}
            s.w.expect(s.w.up,s.w.us,false);
            if(k==1)q.ctl.m->inactive=false;
            if(k==4)q.off({1});
            ++wrong;
        });
        for(unsigned k=0;k<6;++k)exercise([&](Rack &q){
            Scene s(q,slot);s.issue(a::Connect);s.attach(0,true);
            s.probe(true,a::Offered,0);
            OSNumber current{q.number("ASM061AAt")};
            assert(s.admin(Scene::again,&current)==kIOReturnNotReady);
            s.detach();
            assert(s.admin(Scene::again,&s.token)==kIOReturnNotReady);
            if(k==5){
                auto &old=q.bridge[s.index];old.m->children={&s.stray};s.stray.m->provider=&old;
                assert(s.admin(Scene::again,&current)==kIOReturnNotReady);
            }else{
                s.issue(a::Reconnect);s.attach(1,true);
                if(k==0)s.w.disk.m->entry=q.number("ASM061ARouter");
                if(k==1)s.w.up.m->entry=q.number("ASM061APort");
                if(k==2)s.wrapper.m->entry=q.number("ASM061AWrapper");
                if(k==3)s.apple.m->entry+=1;
                if(k==4)s.w.lane.m->entry+=1;
                s.probe(false,a::Refused,1);
            }
            wrong+=3;
        });
    }
    printf("061: %u refusal checks for controller ownership, port and graph changes, timeout, permissions, stale peers and queue generations.\n",wrong);
}
} // namespace Refuse061
