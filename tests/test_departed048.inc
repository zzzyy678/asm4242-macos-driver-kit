// Synthetic receipt from the preparation service. No peer has been
// offered yet. The two PCI planes must independently report no device.
namespace Departed048Tests {
static void cache(Rack &q,unsigned side){
    auto &p=q.p[side];
    p.m->props["IOPCIExpressSlotStatus"]=q.fabric.object<OSNumber>(0x40);
    p.m->props["IOPCIExpressLinkStatus"]=q.fabric.object<OSNumber>(0x3011);
}
static OSData *receipt(Rack &q,unsigned mask){
    auto data=q.fabric.object<OSData>();
    data->payload.resize(sizeof(mask));
    memcpy(data->payload.data(),&mask,sizeof(mask));
    q.prep038.m->props["ASM048Departed"]=data;
    const uint64_t bridgeIDs[]={q.bridge[0].m->entry,q.bridge[1].m->entry};
    auto pair=q.fabric.object<OSData>();
    pair->payload.resize(sizeof(bridgeIDs));
    memcpy(pair->payload.data(),bridgeIDs,sizeof(bridgeIDs));
    q.prep038.m->props["ASM048Bridges"]=pair;
    auto ids=dynamic_cast<OSData *>(q.prep038.m->props.at("ASM040Placeholders"));
    assert(ids && ids->payload.size()==16);
    for(unsigned i=0;i<2;++i)if(mask&(1u<<i)){
        uint64_t gone=0x100010004ULL+i;
        memcpy(ids->payload.data()+8*i,&gone,sizeof(gone));
        auto &p=q.p[i];
        p.m->dtChildren.clear();
        cache(q,i);
        p.config[8]=0x06040001;p.config[0x70]=1;p.config[0x80]=16;
        p.config[0x82]=0x162;p.config[0x8c]=Scope038::board053[4+i].link;
        p.config[0x94]=0x40060;p.config[0x90]=0xc10;
    }
    return data;
}
}
static void departed048Tests(){
    using namespace Departed048Tests;
    const unsigned before=checks;
    for(unsigned i:{0,1})for(unsigned test=0;test<10;++test)exercise([&](Rack &q){
        Poll029::Reservation guard{};
        auto &props=q.prep038.m->props;
        if(test==0){
            props["ASM048Bridges"]=kOSBooleanTrue;
        }else{
            auto flag=receipt(q,1u<<i);
            auto pair=dynamic_cast<OSData *>(props.at("ASM048Bridges"));
            if(test==9)assert(guard.validate(&q.pci));
            switch(test){
                case 1:props.erase("ASM048Bridges");break;
                case 2:props["ASM048Bridges"]=kOSBooleanTrue;break;
                case 3:pair->payload.resize(15);break;
                case 4:pair->payload.push_back(0);break;
                case 5:q.bridge[i].m->entry+=100000;break;
                case 6:q.bridge[1-i].m->entry+=100000;break;
                case 7:case 8:q.prep038.m->copyHook=[&,flag](const char *key){
                    if(strcmp(key,"ASM048Bridges"))return;
                    if(test==7)q.prep038.m->inactive=true;
                    else flag->payload[0]=3;
                };break;
                case 9:pair->payload[i*8]^=1;break;
            }
        }
        assert(!guard.validate(&q.pci));
        Scope038::Pair073 original{};
        assert(!guard.still061(&q.pci,false,original));
        assert(q.p[0].writes.empty() && q.p[1].writes.empty() && requests.empty());
        q.prep038.m->copyHook={};
    });
    for(unsigned i:{0,1})for(unsigned test=0;test<23;++test)exercise([&](Rack &q){
        unsigned mask=1u<<i;
        auto &p=q.p[i];
        auto dt=p.m->dtChildren.at(0);
        auto flag=receipt(q,mask);
        auto &props=q.prep038.m->props;
        auto ids=dynamic_cast<OSData *>(props.at("ASM040Placeholders"));
        auto id=ids->payload.data()+i*8;
        Poll029::Reservation guard{};
        if(test>=19)assert(guard.validate(&q.pci) && guard.departed048()==mask);
        switch(test){
            case 0:flag->payload[0]=4;break;
            case 1:flag->payload.resize(3);break;
            case 2:flag->payload[0]=0;break;
            case 3:props["ASM048Departed"]=kOSBooleanTrue;break;
            case 4:flag->noBytes073=true;break;
            case 5:memset(id,0,8);break;
            case 6:memcpy(id,ids->payload.data()+8*(1-i),8);break;
            case 7:memcpy(id,&q.bridge[i].m->entry,8);break;
            case 8:p.m->dtChildren={dt};dt->m->entry=0x100010004ULL+i;break;
            case 9:p.m->dtParent=q.fabric.dev[2];break;
            case 10:p.m->badIterator=gIODTPlane;break;
            case 11:p.m->missingIterator=gIODTPlane;break;
            case 12:q.bridge[i].m->children={&q.n};break;
            case 13:q.p[1-i].m->dtChildren.clear();break;
            case 14:p.config[0x92]=0x3011;break;
            case 15:p.config[0x9a]=0x40;break;
            case 16:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case 17:p.m->props["Thunderbolt Entry ID"]=kOSBooleanTrue;break;
            case 18:p.onRead080=[&](unsigned k){if(k==0x90)flag->payload[0]=3;};break;
            case 19:props.erase("ASM048Departed");break;
            case 20:id[0]^=1;break;
            case 21:flag->payload[0]=3;break;
            case 22:flag->payload[0]=3-mask;break;
        }
        assert(!guard.validate(&q.pci));
        assert(guard.departed048()==(test>=19?mask:0));
        Scope038::Pair073 original{};
        assert(!guard.still061(&q.pci,false,original));
        assert(!q.pci.mappings && requests.empty() && p.writes.empty() && q.p[1-i].writes.empty());
        p.onRead080={};
    });
    for(unsigned i:{0,1})for(unsigned test=0;test<14;++test)exercise([&](Rack &q){
        const unsigned mask=test==2?3u:test==3?1u<<(1-i):1u<<i;
        auto &p=q.p[i];
        auto dt=p.m->dtChildren.at(0);
        auto flag=receipt(q,mask);
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        PeerTest061::Scene s(q,i+1);
        assert(!q.number("ASM078Offers") && !q.number("ASM078Used"));
        for(unsigned j=0;j<2;++j)if(mask&(1u<<j))cache(q,j);
        s.attach(0,i==1);
        switch(test){
            case 1:p.config[0x90]=0xc00;break;
            case 4:p.config[0x92]=0x3011;break;
            case 5:p.config[0x9a]=0x40;break;
            case 6:cache(q,1-i);break;
            case 7:flag->payload[0]=3;break;
            case 8:q.bridge[i].m->children={&q.n};break;
            case 9:p.m->dtChildren={dt};break;
            case 10:p.m->props.erase("Thunderbolt Path");break;
            case 11:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case 12:q.p[1-i].m->dtChildren.clear();break;
            case 13:p.onRead080=[&](unsigned k){if(k==0x90)p.config[0x92]=0x3011;};break;
        }
        s.w.expect(s.w.up,s.w.us,test<4);
        p.onRead080={};
        s.detach();q.tick();
        assert(q.number("ASM078Used")==((test<4)?1u<<i:0));
        assert(q.number("ASM078Offers")==unsigned(test<4));
        assert(q.p[1-i].writes.empty() && p.writes.size()==unsigned(test==0 || test==2));
        assert(!p.m->linkGetters && !p.m->slotGetters);
        if(test==0){
            assert(q.number("ASM080Result")==5 && p.config[0x90]==0xc00);
            s.attach(1,i==0);s.w.expect(s.w.up,s.w.us,true);s.detach();
            assert(p.writes.size()==1);
        }
    });
    printf("048 boot departure checks passed for %u fixtures on both ports.\n",checks-before);
}
