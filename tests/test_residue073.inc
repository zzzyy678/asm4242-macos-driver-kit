// A service-plane disappearance alone is insufficient for resuming a
// PCI connection. Synthetic two-plane observations, no real tunnels.
namespace Residue073 {
using PeerTest061::Scene;
using namespace PeerOffer060;
#ifdef CONTROL073
constexpr bool legacy=true;
#else
constexpr bool legacy=false;
#endif
static void change(Rack &q,unsigned index,unsigned i){
    auto &p=q.p[index];
    auto dt=p.m->dtChildren.at(0);
    auto alt=q.fabric.object<IOPCIDevice>();
    alt->describe("IOPCIDevice",sizeof(*alt));
    alt->m->props=dt->m->props;alt->m->entry=0x200000001ULL;
    alt->m->dtParent=&p;alt->m->provider=q.bridge+index;
    switch(i){
    case 0:p.m->dtChildren={alt};break; // old nub only in device tree
    case 1:p.m->dtChildren.push_back(alt);break;
    case 2:dt->m->dtChildren.push_back(alt);break;
    case 3:dt->m->entry=0;break;
    case 4:dt->m->entry+=90000;break;
    case 5:dt->m->dtParent=q.p+(1-index);break;
    case 6:dt->m->props.clear();break;
    case 7:p.m->dtParent=nullptr;break;
    case 8:p.m->dtParent=q.fabric.dev[2];break;
    case 9:p.m->badIterator=gIODTPlane;break;
    case 10:p.m->missingIterator=gIODTPlane;break;
    case 11:dt->m->missingIterator=gIODTPlane;break;
    case 12:dt->m->badIterator=gIODTPlane;break;
    case 13:p.m->noDTFirst=true;break;
    case 14:dt->m->entry=q.p[1-index].m->dtChildren.at(0)->m->entry;break;
    case 15:dt->m->entry=q.bridge[index].m->entry;break;
    case 16:p.m->dtChildren.clear();break;
    default:assert(false);
    }
}
}
static void residue073(){
    using namespace Residue073;
    unsigned wake=0,request=0,offer=0,positive=0,receipts=0;
    const unsigned base=checks;
    for(unsigned side:{0,1})for(unsigned i=0;i<17;++i){
        exercise([&](Rack &q){
            q.cold();
            change(q,side,i);
            assert(q.ctl.setProperties(&q.d)==(legacy?kIOReturnSuccess:kIOReturnNotReady));
            if(!legacy)assert(q.pci.writes.empty() && !q.pci.mappings && requests.empty());
            ++wake;
        });
    }
    for(unsigned slot:{1,2})for(unsigned step:{0,1})for(unsigned side:{0,1})
    for(unsigned phase:{0,1,2})for(unsigned i=0;i<17;++i){
        exercise([&](Rack &q){
            Scene s(q,slot);
            if(step){
                s.issue(Connect);s.attach(0,slot==2);s.probe(true,Offered,0);
                s.detach();s.token.value=q.number("ASM061AAt");
            }
            // A loss *after* selection is a change, even during reconnect.
            bool allow=step && slot==side+1 && i==16 && phase==0;
#ifdef DRAFT073
            allow=step && slot==side+1 && i==16;
#endif
            if(phase==0){
                change(q,side,i);
                auto rc=s.admin(step?Scene::again:Scene::connect,&s.token);
                assert(rc==(allow || legacy?kIOReturnSuccess:kIOReturnNotReady));
                if(!allow)++request;
            }else{
                s.issue(step?Reconnect:Connect);
                s.attach(step,slot==1);
                unsigned hits=0;
                auto &reader=s.w.disk.m->copyHook;
                reader=[&](const char *key){
                    if(!strcmp(key,"UID") && ++hits==phase)change(q,side,i);
                };
                bool ok=legacy || allow;
                s.probe(ok,ok?Offered:Refused,step);
                assert(hits>=phase);reader=nullptr;
                if(!allow)++offer;
            }
            if(allow)++positive;
            for(auto &p:q.p)assert(!p.m->linkGetters && !p.m->slotGetters);
            assert(!held && !tables065);
        });
    }
#ifndef CONTROL073
    // Dynamic changes inside a single DT read are a separate control.
    for(unsigned side:{0,1})for(unsigned step:{0,1}){
        exercise([&](Rack &q){
            Scene s(q,side+1);
            if(step){
                s.issue(Connect);s.attach(0,true);s.probe(true,Offered,0);
                s.detach();s.token.value=q.number("ASM061AAt");
            }
            auto &p=q.p[side];
            auto dt=p.m->dtChildren.at(0);
            bool did=false;
            dt->m->copyHook=[&](const char *name){
                if(!did && !strcmp(name,"acpi-path")){did=true;p.m->dtChildren.clear();}
            };
            assert(s.admin(step?Scene::again:Scene::connect,&s.token)==kIOReturnNotReady && did);
            dt->m->copyHook=nullptr;++receipts;
        });
        exercise([&](Rack &q){
            Scene s(q,side+1);
            s.issue(Connect);s.attach(0,false);s.probe(true,Offered,0);s.detach();
            auto &p=q.p[side];p.m->dtChildren.clear();
            auto old=q.fabric.object<IOPCIDevice>();
            s.token.value=q.number("ASM061AAt");
            if(step)p.m->badIterator=gIODTPlane;
            else p.m->missingIterator=gIODTPlane;
            assert(s.admin(Scene::again,&s.token)==kIOReturnNotReady);
            p.m->badIterator=p.m->missingIterator=0;
            s.issue(Reconnect);
            if(step)p.m->dtChildren={old};
            else p.m->dtParent=nullptr;
            s.attach(1,true);s.probe(false,Refused,1);++receipts;
        });
    }
    {
        early038::Lab e;
        propertyFail038="ASM040Placeholders";
        e.attempt(false,2,1);
        ++receipts;
    }
    for(unsigned i=0;i<132;++i)exercise([&](Rack &q){
        auto &dict=q.prep038.m->props;
        auto d=dynamic_cast<OSData *>(dict.at("ASM040Placeholders"));
        assert(d && d->payload.size()==16);
        q.cold();
        if(i<128)d->payload[i/8]^=uint8_t(1U<<(i%8));
        if(i==128)d->payload.resize(15);
        if(i==129)dict.erase("ASM040Placeholders");
        if(i==130)dict["ASM040Placeholders"]=kOSBooleanTrue;
        if(i==131)d->noBytes073=true;
        assert(q.ctl.setProperties(&q.d)==kIOReturnNotReady);
        assert(q.pci.writes.empty() && !q.pci.mappings && requests.empty());++receipts;
    });
#endif
    printf("073 residual DT: wake %u, selection %u, probe %u, escaped %u, permitted absence %u, extra checks %u, racks %u.\n",
        wake,request,offer,legacy?wake+request+offer:0,positive,receipts,checks-base);
}
