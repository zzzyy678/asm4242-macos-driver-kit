#include "Mock038.hpp"
#include "UsbInterrupt.hpp"
#include "acpi038.inc"
// The simulated Apple PM and ring managers only update their own synthetic
// storage. These tests are not evidence of real DMA, timing or connectivity.
using namespace Poll029;
template<class T,size_t Size>struct Blob:T {unsigned char storage[Size-sizeof(T)]{};};
struct Rack {
    IOWorkLoop wl;
    ASM4242PollHAL h;
    ASM4242PollControl ctl;
    Blob<IOService,0x198> controller;
    Blob<IOService,0xe8> n;
    IOPCIDevice pci,dp,p[2];
    IOService bus,pp,bridge[2];
    IOMemoryMap mem;
    OSString path{"IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P3@30000/UHI0@0"};
    OSString owner{"AppleThunderboltNHI"},bundle{"dev.zzzyy678.ASM4242CM"};
    OSData flag;
    OSDictionary d;
    Blob<OSObject,0x38> manager[2];
    OSArray arrays[2];
    Blob<OSObject,0xe8> ring[count];
    int notified[count]{};
    Fabric036 fabric;
    IOService prep038;
    OSData ids038;
    bool matched=false,started=false;
    int retireState=0;
    auto &at(unsigned o){assert(!(o&3) && o<0x40000);return mem.words[o/4];}
    auto number(const std::string &k){return ctl.m->counters.at(k);}
    auto phase(){return Phase(number("ASMPollPhase"));}
    auto fault(){return Fault(number("ASMPollFault"));}
    Rack(){
        PortTrace037::log={}; // independent, single-threaded synthetic load only
        lastTimer=nullptr;administrator=true;enableFailure=0;warnings=0;failAllocate=0;
        sleepAction=nullptr;pmCallback=nullptr;delivery=nullptr;duringRegister=nullptr;
        changes.clear();requests.clear();
        assert(!held);
        pci.config={{0,0x24251b21},{8,0x0c034001},{4,0},{6,0x10},{16,0xa4600004},{20,0},{0x8a,0},
            {0x50,0x00866805},{0x68,0x000f7811},{0x78,1},{0x7c,0}};
        pci.m->props={{"ASMNativeReady",kOSBooleanTrue},{"TBTFlags",&flag},{"acpi-path",&path}};
        pci.bar=&mem;pci.m->power=2;pci.m->provider=&pp;pp.m->provider=&dp;
        dp.m->provider=&bus;dp.number=3;dp.config[0]=0x24231b21;
        for(unsigned j=0;j<2;++j){
            p[j].config={{0,0x24231b21},{0x92,4113}};
            p[j].number=j;p[j].m->children={bridge+j};bridge[j].describe("IOPCI2PCIBridge",0x88);
            bus.m->children.push_back(p+j);
        }
        ctl.m->wl=h.m->wl=controller.m->wl=n.m->wl=&wl;
        h.describe("ASM4242PollHAL",sizeof(h));n.describe("AppleThunderboltNHI",Q::nhiSize);
        controller.describe("IOThunderboltController",0x198);
        controller.m->provider=&n;n.m->provider=&h;
        h.m->props={{"Hardware Owner",&owner},{"CFBundleIdentifier",&bundle}};
        h.put(0x88,&pci);h.put(0xa0,&wl);h.put(0xa8,&n);h.put(0xb8,&n);
        h.put(0xc8,&ctl);h.put(0xd0,pollOriginalIRQ);h.put(0xd8,&n);h.put(0xe0,&wl);h.put(0xe8,&n);
        h.put(0x118,1U);h.put(0x134,cap);h.put(0x140,0x19800U);h.put(0x144,0x8000U);
        h.put(0x148,0x29800U);h.put(0x14c,imr);h.put(0x150,0x37800U);h.put(0x180,&pci);
        n.put(0x90,&controller);n.put(0x98,&h);
        controller.put(0x90,&wl);
        auto policy=fabric.raw("0000000002000000");
        h.m->props["linkDetails"]=policy;
        uint32_t maximum=1;
        memcpy(&maximum,policy->payload.data()+4,4);
        controller.put(0xe0,maximum);
        fabric.prepare(pci,dp,p,bus,pp,bridge);
        const char *childPaths[]={"IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P0@0/UP0D@0","IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P1@10000/UP1D@0"};
        const uint64_t childIDs[]={4294967945ULL,4294967947ULL};
        for(unsigned i=0;i<2;++i){
            auto stub=fabric.object<IORegistryEntry>();
            stub->describe("IORegistryEntry",0x38);
            stub->m->entry=childIDs[i];stub->m->dtParent=p+i;
            stub->m->props["acpi-path"]=fabric.object<OSString>(childPaths[i]);
            p[i].m->dtChildren={stub};
            p[i].m->dtParent=fabric.dev[3];
            p[i].m->props["IOPCIExpressSlotStatus"]=fabric.object<OSNumber>(0);
            p[i].m->props["IOPCIExpressLinkStatus"]=fabric.object<OSNumber>(4113);
        }

        d.m->props["ASMPollWake040"]=kOSBooleanTrue;
        for(unsigned i=0;i<8;++i)fabric.dev[i]->m->props["acpi-path"]=fabric.object<OSString>(observed038[i]);
        assert(path.value==observed038[8]);
        fabric.dev[3]->config[0]=0x24211b21;
        prep038.describe("ASM4242NativePrep",0x88);prep038.m->provider=&pci;
        prep038.m->entry=0x111110000ULL;pci.m->children={&prep038,&h};
        // Construct the reference bytes independently of Scope038.
        uint64_t image[14]={};
        for(unsigned j=0;j<8;++j)image[j]=fabric.dev[j]->m->entry;
        for(unsigned j=0;j<4;++j)image[8+j]=fabric.link[j]->m->entry;
        image[12]=pp.m->entry;image[13]=pci.m->entry;
        ids038.payload.resize(sizeof(image));memcpy(ids038.payload.data(),image,sizeof(image));
        prep038.m->props["ASM040PreparedIDs"]=&ids038;
#ifndef CONTROL073
        auto receipt=fabric.object<OSData>();
        receipt->payload.resize(sizeof(childIDs));memcpy(receipt->payload.data(),childIDs,sizeof(childIDs));
        prep038.m->props["ASM040Placeholders"]=receipt;
#endif
        at(cap)=paths;
        for(int dir:{0,1}){
            auto &a=manager[dir];
            a.describe(dir?"AppleThunderboltNHIReceiveRingManager":"AppleThunderboltNHITransmitRingManager",0x38);
            a.put(0x10,&n);a.put(0x18,&h);a.put(0x20,paths);a.put(0x28,arrays+dir);
            arrays[dir].describe("IOThunderboltArray",0x38);
        }
        for(unsigned i=0;i<count;++i){
            Key k{i};auto &r=ring[i];
            arrays[k.rx()].m->children.push_back(&r);
            r.describe(k.rx()?"AppleThunderboltNHIReceiveRing":"AppleThunderboltNHITransmitRing",
                        k.rx()?Ring::rxSize:Ring::txSize);
            r.put(0x18,&n);r.put(0x20,&h);r.put(0x2c,k.hop());r.put(0x30,k.desc());r.put(0x34,k.option());
        }
        delivery=[this](void *m,int i,bool rx){
            assert(wl.inGate() && m==manager+rx && !held);
            Key k{unsigned(i)+(rx?paths:0)};++notified[k.bit];
            if(!rx || !i)ring[k.bit].put(0x4c,k.device(at(k.desc()+8)));
        };
    }
    void tick(unsigned n=1){while(n--)lastTimer->tick();}
    bool start(){
        if(!h.start(&pci))return false;
        started=true;matched=ctl.start(&controller);
        return matched;
    }
    void cold(){
        assert(start());tick(128);
        assert(phase()==Phase::Ready && number("ASMColdSamples")==128 && number("ASMColdFlags")==32767);
        assert(!lastTimer->scheduled && pci.mappings==0 && !number("ASMPollWrites"));
        assert(pci.writes.empty() && !pci.config[4] && number("ASMPCIReady")==1);
        assert(!number("ASMPCIChanges") && !number("ASMPCIVerified") && number("ASMPCIStatus")==0x10);
    }
    void arm(){
        cold();
        if(work078){assert(ctl.setProperties(&d)!=0);run078();assert(!number("ASM078WakeResult"));}
        else assert(ctl.setProperties(&d)==0);
        assert((requests==std::vector<unsigned long>{0,3}));
        assert(pci.writes.empty() && !pci.config[4]);
        assert(!number("ASMPCIChanges") && !number("ASMPCIScans") && !number("ASMPCIVerified"));
        assert(pci.m->events.size()==4*26 && (pci.m->events[3*26]&255)==unsigned(Trace035::Event::Requested));
        assert(pci.mappings==1 && lastTimer->scheduled && changes.empty());
        assert(!number("ASMPollAccessible") && number("ASMPollProofNS")==1000000);
        assert(ctl.setProperties(&d)!=0);
    }
    void wake(){
        arm();assert(!h.setPowerState(3,&h));
        assert((pci.writes==std::vector<unsigned>{0x402,0x406}) && pci.config[4]==0x406);
        assert(changes.size()==1 && h.m->publications==1 && lastTimer->scheduled);
        n.put(0xc0,uint8_t(1));n.put(0xcc,paths);n.put(0xd0,2U);
        n.put(0xb0,manager);n.put(0xb8,manager+1);
    }
    void mask(Key k,bool on){
        unsigned r=imr+4*(k.bit/32),v=h.registerRead32(r),bit=1U<<(k.bit%32);
        h.registerWrite32(r,on?v|bit:v&~bit);
        assert(!at(imr) && !at(imr+4));
    }
    void on(Key k,uint32_t options=enable|0x40000000){
        auto &r=ring[k.bit];const unsigned size=k.hop()?4096:k.rx()?17:10;
        unsigned d=k.desc();
        h.registerWrite32(d,0x1000+k.bit*0x10000);
        h.registerWrite32(d+4,1);
        h.registerWrite32(d+12,size|(k.rx()?0x1000000:0));
        if(k.rx())h.registerWrite32(k.option()+4,~0U);
        h.registerWrite32(k.option(),options);
        mask(k,true);
        h.registerWrite32(d+8,k.rx()?size-1:(size-1)<<16);
        if(!k.rx() || !k.hop()){
            r.put(0x10,&ctl);r.put(0x28,uint8_t(1));r.put(0x29,uint8_t(1));
            r.put(0x38,size);r.put(0x48,size-1);r.put(0x4c,0U);r.put(0x50,size-1);
            r.put(0x70,&h);r.put(0x78,&ctl);r.put(k.rx()?0xc0:0xb8,&wl);
        }else{
            // Dedicated RX deliberately has no usable software owner/cursor.
            r.put(0x10,~uint64_t(0));r.put(0x4c,~0U);
        }
    }
    void advance(Key k,unsigned index=1){
        auto &cp=at(k.desc()+8);
        cp=k.rx()?((cp&65535)|(index<<16)):((cp&0xffff0000)|index);
    }
    void off(Key k){
        mask(k,false);
        h.registerWrite32(k.option(),h.registerRead32(k.option())&~enable);
        assert(!(at(k.option())&enable));
    }
    ~Rack(){
        if(matched)ctl.stop(&controller);
        ctl.free();
        if(started)h.stop(&pci);
        h.free();
        if(!warnings)assert(mem.m->refs==1);
        assert(wl.sources.empty() && !held && h.m->refs==1 && wl.m->refs==1 && n.m->refs==1 &&
               controller.m->refs==1 && path.m->refs==1 && owner.m->refs==1 && flag.m->refs==1 &&
               bundle.m->refs==1 && !wl.inGate());
    }
};
static void basic(){
    Rack q;
    q.wake();
    q.tick();
    assert(q.phase()==Phase::Live && q.fault()==Fault::None);
    for(unsigned i=0;i<count;++i){q.on({i});q.advance({i});}
    q.tick(40);
    for(unsigned i=0;i<count;++i){
        assert(q.notified[i]==int(i<=paths?1:Poll027::maxAttempts));
        q.off({i});
    }
    q.h.setPowerState(0,&q.h);q.h.lateSleep();q.tick();
    assert(q.phase()==Phase::Ended && !q.number("ASMPollAccessible") && !lastTimer->scheduled);
    assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0x402,0}) && !q.pci.config[4]);
    assert(q.number("ASMPCIVerified")==4 && q.number("ASMPCIChanges")==4 && !q.number("ASMPCIFirst"));
    assert(q.number("ASMPCIStep")==unsigned(PCI030::Step::Returned) && !q.number("ASMPCIRetained"));
    assert(q.number("ASMPCIAsked")==0x40204060402ULL && q.number("ASMPCIBefore")==0x402040604020000ULL);
    assert(!q.number("ASMPollRejected") && !q.number("ASMPollInvalid") && !q.number("ASMPollPhysicalMask"));
    assert(q.number("ASMPollRetiredTX") && q.number("ASMPollRetiredRX") && q.number("ASMPollRetiredIPTX")==20);
    assert(q.number("ASMPollTxIP")==20 && q.number("ASMPollRxIP")==80);
    assert(!q.h.setPowerState(3,&q.h) && changes.size()==2);
    auto old=q.at(0);
    q.h.registerWrite32(0,0x9000);assert(q.at(0)==old);
    assert(q.ctl.setProperties(&q.d)!=0);
}
static unsigned checks=0;
template<class F>void exercise(F test){
    auto env=std::make_unique<Rack>();
    test(*env);
    ++checks;
}
static void broken(){
    for(unsigned i=0;i<8;++i)exercise([&](Rack &q){
        switch(i){
            case 0:q.flag.flags=9;break;
            case 1:q.pci.config[0]=0;break;
            case 2:q.pci.config[8]=0;break;
            case 3:q.pci.m->props["IOPCITunnelID"]=kOSBooleanTrue;break;
            case 4:q.path.value.clear();break;
            case 5:q.pci.owner=&q.ctl;break;
            case 6:q.pci.m->inactive=true;break;
            case 7:failAllocate=1;break;
        }
        assert(!q.start() && !q.pci.mappings && requests.empty());
    });
    for(unsigned j:{1,2})exercise([&](Rack &q){
        q.wl.failAdd=j;assert(!q.start());assert(q.wl.sources.empty());
    });
    for(unsigned i=0;i<13;++i)exercise([&](Rack &q){
        assert(q.start());q.tick(127);
        switch(i){
            case 0:q.h.put(0x130,uint8_t(1));break;
            case 1:q.h.put(0xc8,0ULL);break;
            case 2:q.h.put(0x1a0,&q.wl);break;
            case 3:q.n.put(0xc0,uint8_t(1));break;
            case 4:q.n.put(0xb0,&q.n);break;
            case 5:q.n.m->size+=8;break;
            case 6:q.h.put(0xd0,0ULL);break;
            case 7:q.h.put(0xa0,0ULL);break;
            case 8:q.h.put(0x118,0U);break;
            case 9:q.h.put(0x14c,0U);break;
            case 10:q.controller.m->provider=nullptr;break;
            case 11:q.h.forcePowerState(3);break;
            case 12:q.h.put(0x98,uint8_t(1));break;
        }
        q.tick();assert(q.phase()==Phase::Ended && !q.pci.mappings && !lastTimer->scheduled);
        assert(q.ctl.setProperties(&q.d)!=0 && requests.empty());
    });
    exercise([](Rack &q){assert(q.start());q.controller.m->busy=1;q.tick(130);q.controller.m->busy=0;
        q.tick();assert(q.phase()==Phase::Ready && q.number("ASMColdWaits")==3);});
    exercise([](Rack &q){assert(q.start());q.pci.config[4]=2;q.tick(188);
        assert(q.phase()==Phase::Ended && !lastTimer->scheduled && !q.number("ASMPCIReady"));});
    for(unsigned i=0;i<21;++i)exercise([&](Rack &q){
        q.cold();
        switch(i){
            case 0:q.p[1].config[0x92]|=0x2000;break;
            case 1:q.p[0].config[0x92]|=0x800;break;
            case 2:q.p[0].m->busy=1;break;
            case 3:q.bridge[1].m->children.push_back(&q.ctl);break;
            case 4:q.bus.m->children.push_back(&q.p[1]);break;
            case 5:q.p[1].config[0x92]=0;break;
            case 6:q.pci.config[4]=6;break;
            case 7:q.pci.config[0x68]^=0x80000000;break;
            case 8:q.pci.config[0x50]^=0x10000;break;
            case 9:q.pci.config[0x7c]|=3;break;
            case 10:q.pci.owner=&q.ctl;break;
            case 11:q.pci.m->power=0;break;
            case 12:q.h.m->power=3;break;
            case 13:q.n.m->inactive=true;break;
            case 14:q.d.m->props["extra"]=kOSBooleanTrue;break;
            case 15:q.d.m->props.clear();break;
            case 16:administrator=false;break;
            case 17:q.wl.thread=true;break;
            case 18:q.wl.gate=true;break;
            case 19:q.h.m->props["Hardware Owner"]=&q.path;break;
            case 20:q.dp.number=1;break;
        }
        assert(q.ctl.setProperties(&q.d)!=0 && !q.pci.mappings && changes.empty() && requests.empty());
        q.wl.gate=false;
    });
    for(unsigned i=0;i<7;++i)exercise([&](Rack &q){
        q.cold();if(i==0)lastTimer->fail=true;
        sleepAction=[&](){
            switch(i){
                case 1:return;
                case 2:q.controller.m->inactive=true;break;
                case 3:q.p[0].config[0x92]|=0x2000;break;
                case 4:nowNS+=250000000;break;
                case 5:q.h.lateSleep();break;
                case 6:q.ctl.stop(&q.controller);return;
            }
            q.tick();
        };
        assert(q.ctl.setProperties(&q.d)!=0 && !lastTimer->scheduled && !q.pci.mappings);
        assert(q.ctl.setProperties(&q.d)!=0 && changes.empty() && requests.empty());
    });
    for(unsigned i=0;i<count+10;++i)exercise([&](Rack &q){
        q.cold();
        switch(i){
            case 0:q.pci.bar=nullptr;break;
            case 1:q.mem.offset=1;break;
            case 2:q.mem.len=0x3fff0;break;
            case 3:q.mem.phys+=0x40000;break;
            case 4:q.pci.config[16]|=4;q.pci.config[20]=1;break;
            case 5:q.at(cap)=22;break;
            case 6:q.at(misc)=1;break;
            case 7:q.at(imr)=1;break;
            case 8:q.at(imr+4)=1;break;
            case 9:enableFailure=-1;break;
            default:q.at(Key{i-10}.option())=enable;
        }
        if(i<5 || i==9){
            assert(q.ctl.setProperties(&q.d)!=0 && !lastTimer->scheduled && q.pci.mappings==unsigned(i!=4));
            assert(q.pci.writes.empty() && requests.empty());
        }else{
            assert(!q.ctl.setProperties(&q.d) && q.pci.writes.empty());
            q.h.setPowerState(3,&q.h);q.tick();
            assert((q.pci.writes==std::vector<unsigned>{0x402}));
            assert(q.number("ASMPCIRetained")==1 && q.number("ASM035Gate")!=0);
        }
        assert(q.ctl.setProperties(&q.d)!=0 && changes.empty());
        assert(!q.number("ASMPollWrites") && !q.number("ASMPollAccessible"));
    });
    for(unsigned i=0;i<11;++i)exercise([&](Rack &q){
        q.arm();
        switch(i){
            case 0:q.pci.bar->phys+=0x40000;break;
            case 1:q.pci.config[4]=6;break;
            case 2:q.pci.owner=nullptr;break;
            case 3:q.at(imr+4)=1;break;
            case 4:q.at(misc)=2;break;
            case 5:q.at(Key{17}.option())=enable;break;
            case 6:q.n.m->inactive=true;break;
            case 7:q.h.put(0xb8,0ULL);break;
            case 8:nowNS+=11000000000ULL;break;
            case 9:q.h.put(0x130,uint8_t(0));break;
            case 10:q.h.registerWrite32(0,12);break;
        }
        assert(!q.h.setPowerState(3,&q.h) && changes.empty() && !q.h.m->publications);
        q.tick();assert(q.phase()==Phase::Ended && !q.number("ASMPollAccessible"));
        assert(q.ctl.setProperties(&q.d)!=0 && !q.number("ASMPollWrites"));
    });
}
static void active(){
    for(unsigned tag=0;tag<16;++tag)exercise([&](Rack &q){
        q.pci.config[16]=0xa4600000|tag;
        if(tag==4){q.arm();return;}
        assert(q.start());q.tick(188);
        assert(q.phase()==Phase::Ended && q.ctl.setProperties(&q.d)!=0 && requests.empty() && q.pci.writes.empty());
    });
    for(unsigned i=0;i<4;++i)exercise([&](Rack &q){
        q.wake();
        q.h.setPowerState(3,&q.h);
        assert(changes.size()==1 && q.h.m->publications==1);
        q.on({0});q.on({paths});q.advance({0});q.tick();assert(q.notified[0]==1);
        q.advance({paths});
        pmCallback=[&](unsigned long state){
            if(i==2 && state<3)return;
            auto before=q.at(8);
            q.h.registerWrite32(8,1U<<16);assert(before==q.at(8));
            q.off({0});q.off({paths});
        };
        if(i==0)q.h.systemWillShutdown(1);
        else if(i==1)q.h.lateSleep();
        else if(i==2){q.h.setPowerState(0,&q.h);q.h.lateSleep();}
        else q.h.setPowerState(2,&q.h);
        q.tick();
        assert(!q.notified[paths] && !q.number("ASMPollRunning") && !lastTimer->scheduled);
        assert(!q.number("ASMPollAccessible") && q.phase()==Phase::Ended);
        auto requestsBefore=changes.size();q.h.setPowerState(3,&q.h);
        assert(changes.size()==requestsBefore && q.number("ASMPollRejected")==1);
    });
    for(unsigned j=0;j<3;++j)exercise([&](Rack &q){
        q.wake();q.on({0});q.on({paths});q.advance({0});q.advance({paths});
        delivery=[&](void *,int,bool rx){
            assert(!rx && !held);++q.notified[0];
            if(j==0)q.h.setPowerState(1,&q.h);
            if(j==1)q.controller.m->inactive=true;
            if(j==2){q.off({paths});q.off({0});q.ctl.stop(&q.controller);}
        };
        q.tick();
        assert(q.notified[0]==1 && !q.notified[paths]);
        if(j<2){q.off({0});q.off({paths});}
    });
    for(int j:{0,1,2})exercise([&](Rack &q){
        q.wake();
        if(j==0)q.at(imr)=1;
        if(j==1)q.pci.m->inactive=true;
        if(j==2)lastTimer->fail=true;
        q.tick();assert(!lastTimer->scheduled);
        assert(q.fault()==(j==0?Fault::Mask:j==1?Fault::Owner:Fault::Timer));
    });
    // An incomplete stop is recorded. The mock map retains a reference
    // through free, and further MMIO is refused.
    exercise([](Rack &q){
        q.wake();q.on({0});q.h.systemWillShutdown(1);q.tick();
        assert(q.fault()==Fault::StillRunning && q.number("ASMPollRunning")==1);
        assert(!q.number("ASMPollAccessible") && !lastTimer->scheduled);
        q.h.registerWrite32(Key{0}.option(),0);assert(q.at(Key{0}.option())&enable);
    });
    assert(warnings==1);
    exercise([](Rack &q){
        q.arm();nowNS+=12000000000ULL;q.tick();
        assert(q.phase()==Phase::Ended && !lastTimer->scheduled && q.fault()==Fault::DeadlinePM);
        q.h.setPowerState(3,&q.h);assert(changes.empty());
    });
    exercise([](Rack &q){
        q.wake();assert(q.h.registerRead16(0)==65535 && q.h.registerRead8(1)==255);
        q.h.registerWrite16(imr,1);q.h.registerWrite8(imr+4,2);
        q.h.registerWrite32(imr,1);q.h.registerWrite32(0x37800,42);
        q.h.registerWrite32(0x38208,1);q.h.registerWrite32(0x3f000,5);
        q.h.registerWrite32(0x38c00,390);q.tick();
        assert(q.number("ASMPollRejected")==9 && !q.number("ASMPollWrites"));
        for(auto o:{imr,imr+4,0x37800U,0x38208U,0x3f000U,0x38c00U})assert(!q.at(o));
    });
}
static void misuse(){
    for(unsigned bit:{0U,paths,9U,paths+5})for(unsigned j=0;j<22;++j)exercise([&](Rack &q){
        q.wake();Key k{bit};q.on(k);q.advance(k);
        auto &r=q.ring[bit];auto &m=q.manager[k.rx()];
        if(j>=13 && k.rx() && k.hop()){
            // Dedicated receive dispatch must be independent of these fields.
            r.put(0x48,~0U-j);r.put(0x4c,~0U-j);q.tick();
            assert(q.notified[bit]==1);q.off(k);return;
        }
        switch(j){
            case 0:m.m->size--;break;
            case 1:m.put(0x10,&q.ctl);break;
            case 2:m.put(0x18,&q.ctl);break;
            case 3:m.put(0x20,3U);break;
            case 4:m.put(0x28,0ULL);break;
            case 5:q.arrays[k.rx()].m->children.pop_back();break;
            case 6:q.arrays[k.rx()].m->name="unrelated";break;
            case 7:r.m->name="unrelated";break;
            case 8:r.put(0x18,&q.h);break;
            case 9:r.put(0x20,&q.n);break;
            case 10:r.put(0x2c,k.hop()+1);break;
            case 11:r.put(0x30,0x5800U);break;
            case 12:r.put(0x34,0x49800U);break;
            case 13:r.put(0x28,uint8_t(0));break;
            case 14:r.put(0x29,uint8_t(0));break;
            case 15:r.put(0x38,~0U);break;
            case 16:r.put(0x48,~0U);break;
            case 17:r.put(0x4c,~0U);break;
            case 18:r.put(0x50,~0U);break;
            case 19:r.put(0x78,0ULL);break;
            case 20:r.put(k.rx()?0xc0:0xb8,&q.n);break;
            case 21:r.put(k.rx()?0xe0:0xcc,uint8_t(1));break;
        }
        q.tick(3);assert(!q.notified[bit]);q.off(k);
    });
}
static void transactions(){
    for(unsigned i=0;i<11;++i)exercise([&](Rack &q){
        q.arm();
        switch(i){
        case 0:q.pci.config[0x8a]=32;break;
        case 1:q.pci.config[6]|=8;break;
        case 2:q.pci.config[0x7c]=3;break;
        case 3:q.pci.config[0x68]|=0x80000000;break;
        case 4:q.pci.config[0x50]|=0x10000;break;
        case 5:q.pci.config[4]=6;break;
        case 6:q.pci.m->power=0;break;
        case 7:q.p[0].config[0x92]|=0x2000;break;
        case 8:q.p[1].config[0x9a]=8;break;
        case 9:q.bridge[1].m->children.push_back(&q.pci);break;
        case 10:q.p[0].config[0x92]=0x1012;break;
        }
        q.h.setPowerState(3,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && changes.empty() && !q.number("ASMPollEntered"));
        assert(!q.number("ASMPollAccessible") && !q.number("ASMPollWrites"));
        assert(q.pci.writes.empty() && !q.number("ASMPCIRetained") && q.number("ASM035Gate")!=0);
        assert(q.number("ASMPCIStep")==unsigned(PCI030::Step::Cold));
    });
    for(unsigned i=0;i<6;++i)exercise([&](Rack &q){
        q.arm();q.pci.onWrite=[&](uint16_t v){
            assert(!held && v==0x402 && !q.h.m->publications && q.pci.writes.size()==1);
            switch(i){
            case 0:q.pci.config[4]=0;break;
            case 1:q.pci.config[4]=0xffff;break;
            case 2:q.pci.owner=nullptr;break;
            case 3:q.mem.phys+=0x40000;break;
            case 4:q.h.lateSleep();break;
            case 5:q.ctl.stop(&q.controller);break;
            }
        };
        q.h.setPowerState(3,&q.h);
        q.pci.onWrite=nullptr;
        if(lastTimer->scheduled)q.tick();
        assert(q.pci.writes.size()==1 && changes.empty() && !q.number("ASMPollWrites"));
        assert(!q.number("ASMPollAccessible") && !lastTimer->scheduled);
        if(i>=4)assert((q.pci.m->events[q.pci.m->events.size()-26+8]>>24)==1);
    });
    for(unsigned i=0;i<5;++i)exercise([&](Rack &q){
        q.arm();q.pci.onWrite=[&](uint16_t v){
            if(v!=0x406)return;
            assert(!held && q.pci.writes.size()==2 && !q.h.m->publications);
            switch(i){
            case 0:q.pci.config[4]=0x402;break;
            case 1:q.pci.config[4]=0xffff;break;
            case 2:q.at(Key{paths+3}.option())=enable;break;
            case 3:q.h.systemWillShutdown(1);break;
            case 4:q.pci.config[0x8a]=32;break;
            }
        };
        q.h.setPowerState(3,&q.h);
        q.pci.onWrite=nullptr;
        q.tick();
        assert(q.phase()==Phase::Ended && changes.empty() && !q.h.m->publications);
        assert(!q.number("ASMPollAccessible") && !q.number("ASMPollWrites"));
        if(i==0)assert((q.pci.writes==std::vector<unsigned>{0x402,0x406,0}));
        else assert(q.pci.writes.size()==2 && q.number("ASMPCIRetained"));
    });
    exercise([](Rack &q){
        q.arm();q.ctl.stop(&q.controller);
        assert(!lastTimer->scheduled && q.pci.writes.empty());
        q.h.setPowerState(3,&q.h);assert(changes.empty());
    });
    exercise([](Rack &q){
        q.wake();q.pci.config[4]=6;q.tick();
        assert(q.phase()==Phase::Ended && q.fault()==Fault::Owner && !q.number("ASMPollAccessible"));
        q.pci.config[4]=0x406;q.h.lateSleep();
        assert(q.pci.writes.size()==2 && q.number("ASMPCIRetained"));
    });
    for(unsigned i=0;i<4;++i)exercise([&](Rack &q){
        q.wake();q.on({0});q.off({0});
        switch(i){
        case 0:q.at(Key{41}.option())=enable;break;
        case 1:q.pci.config[6]|=8;break;
        case 2:q.at(imr+4)=1;break;
        case 3:q.pci.config[0x8a]=32;break;
        }
        q.h.setPowerState(0,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && q.fault()==Fault::Stop && q.pci.writes.size()==2);
        assert(q.number("ASMPCIRetained") && !q.number("ASMPollAccessible"));
        if(!i)assert(q.number("ASMPCIBusyChannels")==1ULL<<41);
    });
}
#include "test_budget036.inc"
#include "test_hold035.inc"
#include "test_history035.inc"
#include "test_transition035.inc"
#include "test_flow034.inc"
#include "test_bridge041.inc"
#include "test_bridge042.inc"
#include "test_bridge043.inc"
#include "test_bridge044.inc"
#include "test_bridge045.inc"
#include "test_ports037.inc"
#include "test_wake_budget037.inc"
#include "test_scope038.inc"
#include "test_caps053.inc"
#include "test_host056.inc"
#include "test_peer061.inc"
#include "test_quiet065.inc"
#include "test_rebind067.inc"
#include "test_vacancy070.inc"
#include "test_residue073.inc"
#ifndef CONTROL073
#include "test_continuity073.inc"
#endif
#include "test_link076.inc"
#include "test_dual078.inc"
#include "test_link080.inc"
#include "test_coexist046.inc"
#include "test_storage046.inc"
#include "test_multiip047.inc"
#include "test_pair047.inc"
#include "test_preboot048.inc"
#include "test_departed048.inc"
#include "test_wait048.inc"
int main(int argc,char **argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    exercise([](Rack &q){
        auto &f=q.fabric;
        auto check=[&](){return Scope038::Scope::usb049(&f.usb);};
        assert(check() && !Scope038::Scope::usb049(&q.pci));
        UsbInterruptLayout layout{0x1000,0x2000};
        assert(layout.matches(0xa4700000,0x8000,7,Budget036::usbBar));
        for(uint64_t address:{0ULL,0xa4600000ULL,0xa4708000ULL,0x1a4700000ULL})
            assert(!layout.matches(address,0x8000,7,Budget036::usbBar));
        assert(!layout.matches(0xa4700000,0x10000,7,Budget036::usbBar));
        assert(!layout.matches(0xa4700000,0x8000,0x8007,Budget036::usbBar));
        for(auto entry:{f.dev[0],f.dev[1],f.dev[2],f.dev[3],f.dev[6],f.dev[8]}){
            auto &a=entry->m->props;
            for(auto key:{"pcidebug","ranges","acpi-path",Budget036::tag,"assigned-addresses"}){
                if(!a.count(key))continue;
                auto saved=a.at(key);a.erase(key);
                assert(!check());a[key]=saved;
            }
            a["IOPCITunnelled"]=kOSBooleanTrue;assert(!check());a.erase("IOPCITunnelled");
            assert(check() && !entry->reads && entry->writes.empty());
        }
    });
    replay048::run();
    departed048Tests();
    waitTests048();
    Pair047::run();mixedTransition047();testsMultiIP047(argc==2?argv[1]:nullptr);tests078();tests080();tests046();storage046();replacement046();
    testLink076();
    residue073();
#ifndef CONTROL073
    Continuity073::run();
#endif
    vacancy070();
    scopeTests038();tests053();
    assert(argc==1 || argc==2);
    wakeBudget037();
    ports037(argc==2?argv[1]:nullptr);
    budgetTests();
    mutationTests();
    holdTests();
    basic();
    broken();
    active();
    misuse();
    transactions();
    history(argc==2?argv[1]:nullptr);
    transitions(argc==2?argv[1]:nullptr);
    flowIntegration(argc==2?argv[1]:nullptr);
    tests041();tests042();tests043();tests044();tests045();
    tests056();
    tests061();
    testQuiet065();
    rebind067();
    printf("047 host integration normal path and %u fixture runs. Cold, privilege, sleep, removal, power, MMIO and typed ring dispatch passed.\n",checks);
}
