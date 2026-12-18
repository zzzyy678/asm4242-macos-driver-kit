// Synthetic dual-port topology. A successful offer allows Apple matching.
// It does not simulate a mounted filesystem or IP throughput.
namespace CoexistTest046 {
using PeerTest061::Scene;
using Model=PortsTest037::Model;
using FlowTest::tx;
using FlowTest::rx;

struct Network {
    Scene &s;
    IOService &lane;
    IOService link,service,transmitter,local,foreign;
    explicit Network(Scene &scene,bool sign=false):s(scene),lane(s.lane(2*s.other+1)){
        assert(lane.m->children.empty());
        Model::link(link,lane,4294970901ULL,"IOThunderboltXDomainLink");
        Model::link(service,link,4294970902ULL,"IOThunderboltXDomainService");
        Model::link(transmitter,service,4294970903ULL,"AppleThunderboltIPTransmitter");
        Model::link(local,s.local,4294970904ULL,"AppleThunderboltIPService");
        Model::link(foreign,link,4294970905ULL,"IOThunderboltXDomainService");
        lane.m->children={&link};
        link.m->children={&service};
        service.m->children={&transmitter};
        s.local.m->children={&local};
        s.put(link,"Vendor ID",0xa27);s.put(link,"Device ID",10);
        s.text(service,"Service Key","network");
        for(auto key:{"Protocol ID","Protocol Version","Protocol Revision"})s.put(service,key,1);
        for(auto n:{&service,&local})s.put(*n,"Protocol Settings",sign?0xffffffff80000003ULL:0x80000003ULL);
        for(auto n:{&transmitter,&local})s.text(*n,"CFBundleIdentifier","com.apple.driver.AppleThunderboltIP");
        s.put(transmitter,"Thunderbolt IP Transmitter State",1);
    }
    Key sendKey=tx,receiveKey=rx;
    void start(uint32_t out=0x90000000U,uint32_t in=0x90008000U,
               uint32_t size=4096,uint32_t pdf=0x2000c,unsigned sendHop=8,unsigned receiveHop=8){
        auto &q=s.q;
        sendKey={sendHop};receiveKey={paths+receiveHop};
        const unsigned n=size&0xffff;
        assert(sendHop && sendHop<paths && receiveHop && receiveHop<paths && 2<=n && n<=4096);
        for(Key k:{sendKey,receiveKey}){
            q.h.registerWrite32(k.desc(),0x1000+k.bit*0x10000);
            q.h.registerWrite32(k.desc()+4,1);
            q.h.registerWrite32(k.desc()+12,k.rx()?size:n);
            if(k.rx())q.h.registerWrite32(k.option()+4,pdf);
            q.h.registerWrite32(k.option(),k.rx()?in:out);
            q.mask(k,true);
            q.h.registerWrite32(k.desc()+8,k.rx()?n-1:(n-1)<<16);
            auto &r=q.ring[k.bit];
            if(k.rx()){
                r.put(0x10,~uint64_t(0));r.put(0x4c,~0U);
            }else{
                r.put(0x10,&q.ctl);r.put(0x28,uint8_t(1));r.put(0x29,uint8_t(1));
                r.put(0x38,n);r.put(0x48,n-1);r.put(0x4c,0U);r.put(0x50,n-1);
                r.put(0x70,&q.h);r.put(0x78,&q.ctl);r.put(0xb8,&q.wl);
            }
        }
        q.advance(sendKey,n-1);FlowTest::next(q);
    }
    void stop(){
        s.q.off(receiveKey);s.q.off(sendKey);
    }
    ~Network(){
        for(auto n:{&link,&service,&transmitter,&local,&foreign})assert(n->m->refs==1);
        lane.m->children.clear();s.local.m->children.clear();
    }
};
static void config(Scene &s){
    auto &p=s.q.p[s.index];
    p.config[8]=0x06040001;p.config[0x70]=1;p.config[0x80]=16;
    p.config[0x82]=0x162;p.config[0x8c]=Scope038::board053[4+s.index].link;
    p.config[0x94]=0x40060;p.config[0x90]=0xc10;
}
static void offer(Scene &s,unsigned generation,bool allowed){
    s.attach(generation,generation%2!=0);
    s.w.expect(s.w.up,s.w.us,allowed);
    s.detach();
}
}
static void tests046(){
    using namespace CoexistTest046;
    using FlowTest::next;
    using FlowTest::take;
    const auto before=checks;
    for(unsigned slot:{1,2})for(bool diskFirst:{false,true})for(bool sign:{false,true})exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);config(s);
        auto &p=q.p[s.index];
        if(diskFirst){
            s.attach(0,false);s.w.expect(s.w.up,s.w.us,true);
        }
        Network net(s,sign);net.start();
        const auto initial=take(q);
        if(diskFirst){
            assert(q.number("ASM078Offers")==1 && q.number("ASM078State")==1);
            s.detach();
        }else offer(s,0,true);
        assert(p.writes.empty());
        p.m->dtChildren.clear();
        // Keep the IP rings running through a same-socket disk replug.
        FlowTest::post(q,tx,2,2);q.advance(tx,2);q.advance(rx,2);next(q);
        offer(s,1,true);next(q);
        const auto later=take(q);
        assert(later.tx.epoch==initial.tx.epoch && later.rx.epoch==initial.rx.epoch);
        assert(later.tx.deviceSteps==initial.tx.deviceSteps+3 && later.rx.deviceSteps==initial.rx.deviceSteps+2);
        assert(!later.tx.waiting && !later.tx.done && !later.tx.unposted);
        assert(q.number("ASM078State")==1 && q.number("ASM078Offers")==2 && !q.number("ASM078Reason"));
        assert(q.number("ASM080Writes")==1 && q.number("ASM080Port")==slot && p.config[0x90]==0xc00);
        assert(q.p[s.other].writes.empty() && !q.number("ASMPollInvalid") && !q.number("ASMPollRejected"));
        net.stop();
    });
    // Every local/remote feature combination, including independent bit 31.
    // Vary the remote identity or omit it, keeping the local controller fixed.
    for(unsigned slot:{1,2})for(unsigned row=0;row<64;++row)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        Scene s(q,slot);
        Network net(s);
        constexpr unsigned vendors[]={0x8086,0x1022,0x1b21,0};
        constexpr unsigned depths[]={2,3,17,31,127,256,1024,4096};
        const unsigned vendor=vendors[row%4],depth=depths[(row+row/8)%8];
        if(vendor){
            s.put(net.link,"Vendor ID",vendor);s.put(net.link,"Device ID",0x1200+row);
        }else{
            net.link.m->props.erase("Vendor ID");net.link.m->props.erase("Device ID");
        }
        auto features=[](unsigned i){return (i&3U)|((i&4U)?0x80000000U:0U);};
        const unsigned a=features(row/8),b=features(row%8),hop=1+row%(paths-1);
        s.put(net.local,"Protocol Settings",a);s.put(net.service,"Protocol Settings",b);
        const bool pair=(a&b&1U)!=0;
        net.start(pair?0x90000000U:0x80000000U,pair?0x90000000U|(hop<<12):0x80000000U,
                  depth,0x2000c,hop,hop);
        const auto initial=take(q);
        assert(initial.tx.hop==hop && initial.rx.hop==hop && initial.tx.size==depth && initial.rx.size==depth);
        FlowTest::post(q,net.sendKey,0,0);
        q.advance(net.sendKey,0);next(q);
        assert(!take(q).tx.done && take(q).tx.retired==0);
        offer(s,0,true);next(q);
        assert(q.number("ASM078State")==1 && q.number("ASM078Offers")==1 && !q.number("ASM078Reason"));
        assert(q.p[0].writes.empty() && q.p[1].writes.empty() && !q.number("ASMPollInvalid"));
        net.stop();
    });
    const auto positives=checks-before;
    for(unsigned slot:{1,2})for(unsigned t=0;t<34;++t)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        Scene s(q,slot);config(s);
        auto &p=q.p[s.index];
        offer(s,0,true);
        p.m->dtChildren.clear();
        Network net(s);
        if(t==30)net.start(0x90000000U,0x90007000U,256,0x2000c,8,7); // RX paired with wrong TX
        else if(t==31)net.start(0x80000000U,0x80000000U);
        else if(t!=16)net.start(t==17?0x80000000U:0x90000000U,t==18?0x90002000U:0x90008000U,
                           t==27?0x1001000U:4096U,t==28?0x20004U:0x2000cU);
        unsigned visits=0;
        switch(t){
        case 0:net.link.m->name="IOThunderboltSwitchUSB4";break;
        case 1:net.service.m->name="AppleThunderboltIPService";break;
        case 2:net.link.m->children.push_back(&net.foreign);break;
        case 3:s.text(net.service,"Service Key","storage");break;
        case 4:s.put(net.service,"Protocol ID",0);break;
        case 5:s.put(net.service,"Protocol Version",2);break;
        case 6:s.put(net.service,"Protocol Revision",0);break;
        case 7:s.put(net.service,"Protocol Settings",0x80000002U);break;
        case 8:s.text(net.transmitter,"CFBundleIdentifier","unrelated");break;
        case 9:s.put(net.transmitter,"Thunderbolt IP Transmitter State",0);break;
        case 10:net.transmitter.m->inactive=true;break;
        case 11:net.transmitter.m->provider=&net.link;break;
        case 12:s.local.m->children.clear();break;
        case 13:s.text(net.local,"CFBundleIdentifier","unrelated");break;
        case 14:s.put(net.local,"Protocol Settings",0x80000002U);break;
        case 15:net.lane.m->children.clear();break;
        case 16:case 17:case 18:case 27:case 28:case 30:case 31:break;
        case 29:s.put(net.service,"Protocol Settings",0x80000007U);break;
        case 32:net.service.m->props.erase("Protocol Settings");break;
        case 33:s.put(net.local,"Protocol Settings",0x100000003ULL);break;
        case 19:q.on({9});break;
        case 20:q.mask(rx,false);break;
        case 21:net.lane.m->children.clear();net.link.m->provider=&s.lane(2*s.other+2);
                s.lane(2*s.other+2).m->children={&net.link};break;
        case 22:net.foreign.m->provider=&net.transmitter;net.transmitter.m->children={&net.foreign};break;
        case 23:net.foreign.m->provider=&net.lane;net.lane.m->children.push_back(&net.foreign);break;
        case 24:case 25:case 26:
            // Mutate only after the initial checks, just before link recovery.
            p.onRead080=[&](unsigned k){
                if(k!=0x90 || ++visits!=1)return;
                if(t==24)net.service.m->entry+=100;
                if(t==25){q.mask(tx,false);q.mask(tx,true);}
                if(t==26)net.transmitter.m->inactive=true;
            };
            break;
        }
        offer(s,1,false);
        p.onRead080={};
        if(t>=24 && t<=26)assert(visits);
        assert(p.writes.empty() && q.p[s.other].writes.empty() && p.config[0x90]==0xc10);
        next(q);
        assert(q.number("ASM078Offers")==1 && (q.number("ASM078State")&4));
        if(t==19)q.off({9});
        if(t!=16)net.stop();
    });
    printf("046: %u bridge/storage order and replug cases, %u topology, ring and late-change refusals.\n",
           unsigned(positives),unsigned(checks-before-positives));
}
