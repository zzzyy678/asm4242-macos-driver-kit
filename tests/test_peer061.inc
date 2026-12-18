// No real IOService or PCI accesses here. The Apple side of the pairing
// is supplied explicitly for the positive cases. A yield is not a tunnel.
namespace PeerTest061 {
using namespace PeerOffer060;
using Model=PortsTest037::Model;
using IO=IOService;
struct Scene {
    Rack &q;
    HostTest056::Wiring w;
    const unsigned slot,index,other;
    IO local,physical[4],extra[4],apple,wrapper,stray;
    ASM4242PCIHold sibling;
    OSNumber token{0};
    bool hadRings=true;
    template<class T>void put(IO &s,const char *key,T n){
        s.m->props[key]=q.fabric.object<OSNumber>(uint64_t(n));
    }
    void text(IO &s,const char *key,const char *str){s.m->props[key]=q.fabric.object<OSString>(str);}
    IO &lane(unsigned i){assert(i>=1 && i<=4);return i==slot*2-1?w.lane:physical[i-1];}
    IO bootWrap[2],bootRouter[2],bootPort[2],bootApple[2];
    void boot(unsigned i,bool wrapped,unsigned fault){
        auto &path=lane(1+2*i);
        auto &router=bootRouter[i],&port=bootPort[i],&appleOwner=bootApple[i],&wrapper=bootWrap[i];
        auto &endpoint=*static_cast<IOPCIDevice *>(q.bridge[i].m->children.at(0));
        const U base=4294971100ULL+10*i,uid=0x1234000000000030ULL+i;
        Model::link(wrapper,path,base);Model::link(router,wrapped?wrapper:path,base+1,"IOThunderboltSwitchUSB4");
        Model::link(port,router,base+2);Model::link(appleOwner,port,base+3,"AppleThunderboltPCIUpAdapter");
        path.m->children={wrapped?&wrapper:&router};wrapper.m->children={&router};router.m->children={&port};
        put(wrapper,"Port Number",1);put(wrapper,"Adapter Type",1);
        for(auto obj:{&port,&router}){put(*obj,"Vendor ID",0x1234);put(*obj,"Device ID",0x7100+i);}
        put(router,"Depth",1);put(router,"UID",uid);
        put(router,"Route String",2*i+1);put(router,"Upstream Port Number",1);
        put(port,"Port Number",3);put(port,"Adapter Type",0x100102);
        if(fault==1)put(router,"Route String",3-2*i);
        if(fault==2)put(router,"UID",0);
        if(fault==3)endpoint.m->entry++;
        if(fault==4)endpoint.m->props["class-code"]=q.fabric.word(1);
        if(fault==5)q.p[i].m->props.erase("IOPCIOnline");
        if(fault==6)q.pci.owner=&q.ctl;
        if(fault==7)q.p[i].m->dtChildren.clear();
        if(fault==8)put(port,"PCI Entry ID",endpoint.m->entry);
        w.expect(port,w.us,!fault || fault>=9);
        if(fault && fault<9){if(fault==6)q.pci.owner=&q.h;return;}
        if(fault==9){w.expect(port,w.us,false);return;}
        if(fault==10)return;
        put(appleOwner,"Adapter Type",0x100102);put(appleOwner,"IOProbeScore",4096);
        text(appleOwner,"CFBundleIdentifier","com.apple.driver.AppleThunderboltPCIUpAdapter");
        port.m->children={&appleOwner};
        put(port,"PCI Entry ID",endpoint.m->entry+(fault==11));
        put(endpoint,"Thunderbolt Entry ID",port.m->entry+(fault==12));put(endpoint,"IOPCIHPType",48);
        auto guid=q.fabric.object<OSData>();guid->payload.resize(8);memcpy(guid->payload.data(),&uid,8);
        if(fault==13)guid->payload[0]^=1;
        endpoint.m->props["Tunnel Endpoint GUID"]=guid;
    }
    Scene(Rack &r,unsigned chosen,U rootUID=0,unsigned mask=0,unsigned fault=0,bool late=false):q(r),w(q,chosen),slot(chosen),index(chosen-1),other(2-chosen){
        assert(slot==1 || slot==2);
        if(rootUID)w.host.value=rootUID;
        for(auto device:q.fabric.dev)device->describe("IOPCIDevice",sizeof(IOPCIDevice));
        for(auto &p:q.p)if(!p.getProperty("IOPCIOnline")){put(p,"IOPCIExpressSlotStatus",0);put(p,"IOPCIExpressLinkStatus",4113);}
        q.ctl.describe("ASM4242PollControl",sizeof(q.ctl));
        q.ctl.m->entry=4294968390ULL;
        Model::link(local,q.controller,4294968391ULL,"IOThunderboltLocalNode");
        q.controller.m->children={&q.ctl,&local,&w.parent};
        w.parent.m->children={&w.root};
        put(w.root,"Max Port Number",11);
        for(unsigned i=1;i<=4;++i){
            auto &s=lane(i);
            Model::link(s,w.root,4294970466ULL+i);
            put(s,"Port Number",i);put(s,"Adapter Type",1);
            put(s,"Lane",i%2?1:2);put(s,"Dual-Link Port",i%2?i+1:i-1);
            put(s,"Vendor ID",0x174c);put(s,"Device ID",0x2428);
            text(s,"Socket ID",i<3?"1":"2");
            w.root.m->children.push_back(&s);
        }
        for(auto &s:w.down)w.root.m->children.push_back(&s);
        for(unsigned j=0;j<4;++j){
            auto &s=extra[j];Model::link(s,w.root,4294970473ULL+j);
            put(s,"Port Number",8+j);put(s,"Adapter Type",j<2?0x200101:0xe0101);
            put(s,"Vendor ID",0x174c);put(s,"Device ID",0x2428);
            w.root.m->children.push_back(&s);
        }
        w.enter();q.on({0});q.on({paths});q.tick(4);
        if(!late)for(unsigned i=0;i<2;++i)if(mask&(1u<<i))boot(i,i==1,fault);
        w.expect(w.down[index],w.dn,true);
        auto &selected=w.down[index];auto &unselected=w.down[other];
        Model::link(apple,selected,4294970480ULL,"AppleThunderboltPCIDownAdapter");
        put(apple,"IOProbeScore",4096);put(apple,"Adapter Type",0x100101);
        text(apple,"CFBundleIdentifier","com.apple.driver.AppleThunderboltPCIDownAdapter");
        selected.m->children={&apple};
        put(selected,"PCI Entry ID",q.p[index].m->entry);
        text(selected,"PCI Path",PeerScope061::forward061[index]);
        put(q.p[index],"Thunderbolt Entry ID",selected.m->entry);
        text(q.p[index],"Thunderbolt Path",PeerScope061::reverse061[index]);
        if(q.h.getProperty("ASMAutoDual078")==kOSBooleanTrue){
            w.expect(unselected,w.dn,true);
            Model::link(stray,unselected,4294970481ULL,"AppleThunderboltPCIDownAdapter");
            put(stray,"IOProbeScore",4096);put(stray,"Adapter Type",0x100101);
            text(stray,"CFBundleIdentifier","com.apple.driver.AppleThunderboltPCIDownAdapter");
            unselected.m->children={&stray};
            put(unselected,"PCI Entry ID",q.p[other].m->entry);
            text(unselected,"PCI Path",PeerScope061::forward061[other]);
            put(q.p[other],"Thunderbolt Entry ID",unselected.m->entry);
            text(q.p[other],"Thunderbolt Path",PeerScope061::reverse061[other]);
            if(late)for(unsigned i=0;i<2;++i)if(mask&(1u<<i))boot(i,i==0,fault);
            nowNS+=11000000000ULL;q.tick();
            if(fault){assert(q.number("ASM078State")!=1);return;}
            assert(q.phase()==Phase::Live && q.number("ASM078State")==1 && q.number("ASM078Port2"));
            assert(!q.number("ASM037PortPublished"));
            return;
        }
        sibling.describe("ASM4242PCIHold",sizeof(sibling));
        Model::claim(sibling,unselected,w.dn,4294970481ULL);
        put(sibling,"ASMPCIHoldActive",sibling.m->counters.at("ASMPCIHoldActive"));
        put(sibling,"IOProbeScore",16384);
        text(sibling,"CFBundleIdentifier","dev.zzzyy678.ASM4242CM");
        unselected.m->children={&sibling};
        nowNS+=11000000000ULL;q.tick();
        assert(q.phase()==Phase::Live);
        token.value=q.number("ASM061Challenge");
        assert(token.value && token.value<nowNS && q.number("ASM056Stage")==4);
        assert(q.number("ASM037PortPublished")==1);
    }
    void attach(unsigned generation,bool wrapped){
        assert(w.lane.m->children.empty());
        auto prefix=4294970500ULL+8*generation;
        Model::link(wrapper,w.lane,prefix);
        put(wrapper,"Port Number",1);put(wrapper,"Adapter Type",1);
        w.lane.m->children={wrapped?&wrapper:&w.disk};
        wrapper.m->children.clear();if(wrapped)wrapper.m->children={&w.disk};
        Model::link(w.disk,wrapped?wrapper:w.lane,prefix+1,"IOThunderboltSwitchUSB4");
        Model::link(w.up,w.disk,prefix+2);
        w.disk.m->children={&w.up};nowNS+=1000000;
    }
    void detach(){
        w.lane.m->children.clear();wrapper.m->children.clear();w.disk.m->children.clear();
        nowNS+=11000000000ULL;
    }
    IOReturn admin(const char *key,OSObject *stamp){
        const auto original=q.d.m->props;
        q.d.m->props={{key,stamp}};
        const auto requests0=requests;
        const auto counters=PortTrace037::log.count();
        const auto reads=q.pci.reads;
        const auto writes=q.pci.writes;
        std::vector<uint32_t> bar(std::begin(q.mem.words),std::end(q.mem.words));
        const auto result=q.ctl.setProperties(&q.d);
        assert(requests==requests0 && counters==PortTrace037::log.count());
        assert(q.pci.reads==reads && q.pci.writes==writes && !std::memcmp(bar.data(),q.mem.words,sizeof(q.mem.words)));
        q.d.m->props=original;
        return result;
    }
    static constexpr auto inspect="ASMInspectEnclosure040";
    static constexpr auto connect="ASMConnectEnclosure040";
    static constexpr auto again="ASMReconnectEnclosure040";
    void issue(PeerOffer060::Mode m){
        auto key=m==Connect?connect:m==Reconnect?again:inspect;
        if(m==Reconnect)token.value=q.number("ASM061AAt");
        assert(token.value);
        auto rc=admin(key,&token);
        if(rc!=kIOReturnSuccess){
            fprintf(stderr,"request failed: slot %u, mode %llu, rc %d, reason %llu\n",slot,
                    (unsigned long long)m,rc,(unsigned long long)q.ctl.m->counters["ASM061Preflight"]);
        }
        assert(rc==kIOReturnSuccess && q.number("ASM061Preflight")==0);
        assert(q.number(m==Reconnect?"ASM061BState":"ASM061AState")==Open);
        assert(admin(key,&token)==kIOReturnNotReady);
    }
    void probe(bool offer,U stage,unsigned iteration){
        w.expect(w.up,w.us,offer);
        nowNS+=1100000000;q.tick();
        const auto actual=q.number(iteration?"ASM061BState":"ASM061AState");
        assert(actual==stage);
        if(stage==Offered || stage==Observed){
            assert(q.number(iteration?"ASM061BPort":"ASM061APort")==w.up.m->entry);
            assert(q.number(iteration?"ASM061BRouter":"ASM061ARouter")==w.disk.m->entry);
            assert(q.number(iteration?"ASM061BWrapper":"ASM061AWrapper")==
                   (w.disk.m->provider==&wrapper?wrapper.m->entry:0));
        }
        w.expect(w.up,w.us,false);
    }
    ~Scene(){
        if(hadRings && q.phase()==Phase::Live){q.off({0});q.off({paths});}
        assert(!held && local.m->refs==1 && wrapper.m->refs==1 && sibling.m->refs==1 && apple.m->refs==1);
        for(auto &s:physical)assert(s.m->refs==1);
        for(auto &s:extra)assert(s.m->refs==1);
        q.controller.m->children.clear();
        if(!q.h.getProperty("ASMAutoDual078"))sibling.stop(&w.down[other]);
    }
};
}
#include "test_refuse061.inc"
static void tests061(){
    Refuse061::run();
    using namespace PeerTest061;
    for(unsigned port:{1,2})exercise([&](Rack &q){
        Scene s(q,port);s.issue(PeerOffer060::Connect);s.attach(0,true);
        s.probe(true,PeerOffer060::Offered,0);
        s.detach();s.issue(PeerOffer060::Reconnect);s.attach(1,false);
        s.w.peer.value+=100;
        s.probe(false,PeerOffer060::Refused,1);
        assert(q.p[0].writes.empty() && q.p[1].writes.empty());
    });
    for(unsigned slot:{1,2})for(bool wrapped:{false,true})exercise([&](Rack &q){
        Scene s(q,slot);s.issue(PeerOffer060::Connect);s.attach(0,wrapped);
        s.probe(true,PeerOffer060::Offered,0);
        s.detach();s.issue(PeerOffer060::Reconnect);s.attach(1,!wrapped);
        s.probe(true,PeerOffer060::Offered,1);
        assert(q.number("ASM061APort")!=q.number("ASM061BPort"));
    });
}
