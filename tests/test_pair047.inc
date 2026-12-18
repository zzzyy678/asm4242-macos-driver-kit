// Simulated PCIe siblings. Attach is the probe, online is the separate
// Apple publication after it, and disconnect removes both registry planes.
namespace Pair047 {
using PeerTest061::Scene;
using Model=PortsTest037::Model;
using FlowTest::next;
struct Box {
    Scene &s;
    unsigned slot,i;
    IOService &lane;
    IOService wrapper,router,port,apple;
    IOPCIDevice endpoint;
    OSData guid;
    uint64_t uid;
    Box(Scene &scene,unsigned socket,unsigned vendor,unsigned product):s(scene),slot(socket),i(slot-1),
        lane(s.lane(2*slot-1)),uid((uint64_t(vendor)<<48)+slot+40){
        for(auto obj:{&port,&router}){
            s.put(*obj,"Vendor ID",vendor);s.put(*obj,"Device ID",product);
        }
        s.put(router,"Depth",1);s.put(router,"UID",uid);
        s.put(router,"Route String",2*slot-1);s.put(router,"Upstream Port Number",1);
        s.put(wrapper,"Port Number",1);s.put(wrapper,"Adapter Type",1);
        s.put(port,"Port Number",3+slot);s.put(port,"Adapter Type",0x100102);
        s.put(apple,"Adapter Type",0x100102);s.put(apple,"IOProbeScore",4096);
        s.text(apple,"CFBundleIdentifier","com.apple.driver.AppleThunderboltPCIUpAdapter");
        s.put(endpoint,"IOPCIHPType",48);
        endpoint.m->props["IOPCITunnelled"]=kOSBooleanTrue;
        guid.payload.resize(8);memcpy(guid.payload.data(),&uid,8);
        endpoint.m->props["Tunnel Endpoint GUID"]=&guid;
        auto &p=s.q.p[i];
        p.config[8]=0x06040001;p.config[0x70]=1;p.config[0x80]=16;
        p.config[0x82]=0x162;p.config[0x8c]=Scope038::board053[4+i].link;
        p.config[0x94]=0x40060;p.config[0x90]=0xc00;
    }
    void probe(unsigned gen,bool wrapped,bool ok){
        const auto base=4294985000ULL+gen*10;
        assert(lane.m->children.empty());
        Model::link(wrapper,lane,base);
        Model::link(router,wrapped?wrapper:lane,base+1,"IOThunderboltSwitchUSB4");
        Model::link(port,router,base+2);
        wrapper.m->children={&router};lane.m->children={wrapped?&wrapper:&router};
        router.m->children={&port};
        s.w.expect(port,s.w.us,ok);
    }
    void online(){
        auto &p=s.q.p[i];
        auto &b=s.q.bridge[i];
        const auto base=port.m->entry;
        Model::link(apple,port,base+1,"AppleThunderboltPCIUpAdapter");
        Model::link(endpoint,b,base+2,"IOPCIDevice");
        s.put(port,"PCI Entry ID",endpoint.m->entry);
        s.put(endpoint,"Thunderbolt Entry ID",port.m->entry);
        port.m->children={&apple};b.m->children={&endpoint};
        p.m->props["IOPCIOnline"]=kOSBooleanTrue;p.m->dtChildren={&endpoint};
        endpoint.m->dtParent=&p;
    }
    void detach(){
        auto &p=s.q.p[i];
        lane.m->children.clear();port.m->children.clear();port.m->props.erase("PCI Entry ID");
        p.m->props.erase("IOPCIOnline");p.m->dtChildren.clear();
        s.q.bridge[i].m->children.clear();p.config[0x90]=0xc10;
    }
};
static void run(){
    const unsigned prior=checks;
    for(unsigned slot:{1,2})for(unsigned t=0;t<28;++t)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);
        Box a(s,slot,0x1234,0x5678),b(s,3-slot,t==1?0x1234:0x8086,t==1?0x5678:0x2444);
        auto &p=q.p[a.i];auto &target=q.p[b.i];
        a.probe(0,t%2,true);a.online();next(q);
        if(t<4){
            b.probe(1,t%2==0,true);b.online();next(q);
            assert(q.number("ASM047DualOffer")==2 && q.number("ASM078Used")==3);
            for(unsigned step=2;step<10;step++){
                const bool swap=(step+t)%2;
                auto &leaver=swap?a:b,&stay=swap?b:a;
                const auto saved=q.p[stay.i].writes;
                auto reads=q.p[stay.i].reads;
                const auto id=stay.endpoint.m->entry;
                leaver.detach();next(q);next(q);
                assert(q.number(leaver.slot==1?"ASM047Vacant1":"ASM047Vacant2")==q.number(leaver.slot==1?"ASM047Offer1":"ASM047Offer2"));
                if(t>=2){
                    leaver.uid+=101;s.put(leaver.router,"UID",leaver.uid);
                    memcpy(leaver.guid.payload.data(),&leaver.uid,8);
                }
                leaver.probe(step,step%3==0,true);leaver.online();next(q);
                assert(q.number("ASM047DualOffer")==step+1 && q.number("ASM078Offers")==step+1);
                assert(q.p[stay.i].writes==saved && q.p[stay.i].reads==reads && stay.endpoint.m->entry==id);
                assert(q.number("ASM080Port")==leaver.slot && q.number("ASM080Writes")==step-1);
            }
            a.detach();b.detach();
            return;
        }
        const auto before=p.reads;
        switch(t){
        case 4:a.guid.payload[0]^=1;break;
        case 5:a.endpoint.m->props.erase("IOPCITunnelled");break;
        case 6:p.m->props.erase("IOPCIOnline");break;
        case 7:q.bridge[a.i].m->children.clear();break;
        case 8:p.m->dtChildren.clear();break;
        case 9:q.bridge[a.i].m->children.push_back(&a.port);break;
        case 10:s.put(a.port,"PCI Entry ID",5);break;
        case 11:s.put(a.endpoint,"Thunderbolt Entry ID",9);break;
        case 12:a.apple.m->inactive=true;break;
        case 13:s.put(a.apple,"IOProbeScore",16384);break;
        case 14:a.router.m->entry++;break;
        case 15:s.put(a.router,"UID",a.uid+5);break;
        case 16:s.put(b.router,"UID",a.uid);break;
        case 17:target.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
        case 18:a.endpoint.m->inactive=true;break;
        case 19:p.m->dtChildren.push_back(&a.port);break;
        case 20:p.m->power=0;break;
        case 21:s.put(a.endpoint,"IOPCIHPType",0x31);break;
        case 22:a.lane.m->children.clear();break;
        case 23:a.port.m->children.clear();break;
        case 24:a.apple.m->children={&a.wrapper};break;
        case 25:a.endpoint.m->provider=&q.bridge[b.i];break;
        case 26:s.text(a.apple,"CFBundleIdentifier","unknown");break;
        case 27:static_cast<OSData *>(p.m->props.at("ranges"))->payload[3]^=1;break;
        }
        b.probe(1,false,false);next(q);
        assert(p.reads==before && p.writes.empty() && target.writes.empty());
        assert((q.number("ASM078State")&4) && !q.number("ASM047DualOffer"));
        a.detach();b.detach();
    });
    printf("047: %u dual storage cases, both directions, 64 reattachments, identity and PCI/DT mismatch refusals.\n",checks-prior);
}
}

static void mixedTransition047(){
    using namespace Pair047;
    unsigned before=checks;
    for(unsigned slot:{1,2})for(bool newest:{false,true})for(bool fail:{false,true})exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        Scene s(q,slot);
        CoexistTest046::Network net(s);
        NetworkTest047::Path second{{6},{paths+9}};
        if(newest)second.start(q,6);
        net.start(0x90000000,0x90003000,512,fail?0x20004:0x2000c,3,4);
        if(!newest)second.start(q,6);
        next(q);
        auto both=NetworkTest047::take(q);
        assert(both.paired==both.current && !both.invalid);
        second.stop(q);next(q);
        auto left=NetworkTest047::take(q);
        assert(left.current==(net.sendKey.flag()|net.receiveKey.flag()));
        assert(NetworkTest047::point(left,net.sendKey).epoch==NetworkTest047::point(both,net.sendKey).epoch);
        CoexistTest046::offer(s,0,!fail);
        next(q);
        assert(q.number("ASM078Offers")==!fail && q.p[0].writes.empty() && q.p[1].writes.empty());
        net.stop();
    });
    for(unsigned slot:{1,2})for(unsigned step=1;step<=3;++step)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);
        Box a(s,slot,0x1234,0x5678),b(s,3-slot,0x8086,0x2444);
        a.probe(0,true,true);a.online();b.probe(1,false,true);b.online();
        b.detach();next(q);
        auto &p=q.p[b.i];
        unsigned reads=0;
        p.onRead080=[&](unsigned k){
            if(k==0x90 && ++reads==step)a.guid.payload[0]^=1;
        };
        b.probe(2,true,false);p.onRead080={};
        assert(reads>=step && p.writes.empty() && q.p[a.i].writes.empty());
        a.detach();b.detach();
    });
    printf("047: %u two-network to mixed transitions and sibling changes during PCIe recovery.\n",checks-before);
}
