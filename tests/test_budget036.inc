static void budgetTests(){
    exercise([](Rack &q){
        q.cold();assert(q.number("ASM036BudgetReason")==0 && q.number("ASM036BudgetChecks")==1 &&
            q.number("ASM036BudgetAccepted")==1 && q.number("ASM036BudgetP0")!=q.number("ASM036BudgetP1"));
    });
}

static void mutationTests(){
    using Why=Budget036::Why;
    unsigned before=checks,n=0;
    exercise([&](Rack &q){
        Poll029::Reservation guard{};
        auto &f=q.fabric;
        assert(!guard.validate(nullptr) && !guard.identity(0));
        assert(guard.validate(&q.pci));
        for(unsigned i=0;i<10;++i){
            auto node=f.dev[i];
            auto d=static_cast<OSData *>(node->m->props.at(i<8?"ranges":"assigned-addresses"));
            auto orig=d->payload;
            for(unsigned j=0;j<orig.size();++j)for(unsigned bit=0;bit<8;bit++){
                d->payload[j]^=uint8_t(1U<<bit);
                assert(!guard.validate(&q.pci));
                d->payload[j]=orig[j];++n;
            }
            d->payload.push_back(0);
            assert(!guard.validate(&q.pci));d->payload=orig;
            d->payload.pop_back();
            assert(!guard.validate(&q.pci));d->payload=orig;
            assert(guard.validate(&q.pci));
        }
        assert(n==(8*96+20+40)*8 && guard.accepted()==11);
        assert(q.pci.writes.empty() && !q.pci.reads && requests.empty() && !q.pci.mappings);
        for(auto p:f.dev)assert(!p->reads && p->writes.empty());
    });
    for(const auto records:{original036,unbounded036,previous036})exercise([&](Rack &q){
        q.fabric.layout(records);
        assert(q.start());q.tick(188);
        assert(q.phase()==Phase::Ended && !q.number("ASM036BudgetAccepted") &&
               q.number("ASM036BudgetReason") && !q.number("ASMEmptyTunnels"));
        assert(q.ctl.setProperties(&q.d)!=0 && !q.pci.mappings && requests.empty() && q.pci.writes.empty());
    });
    for(unsigned i=0;i<18;++i)exercise([&](Rack &q){
        q.cold();
        IOService *s=i<8?q.fabric.dev[i]:i<16?q.fabric.link[i-8]:q.fabric.dev[i-8];
        auto old=s->m->entry;s->m->entry+=100;
        assert(q.ctl.setProperties(&q.d)==kIOReturnNotReady &&
               q.number("ASM036BudgetReason")==unsigned(Why::Generation));
        s->m->entry=old;
        assert(q.phase()==Phase::Ended && q.ctl.setProperties(&q.d)==kIOReturnNotReady);
        assert(!q.pci.mappings && requests.empty() && q.pci.writes.empty());
    });
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<21;++j)exercise([&](Rack &q){
        q.cold();
        auto p=q.fabric.dev[i];auto b=q.fabric.link[i];
        auto &v=p->m->props;
        switch(j){
            case 0:p->m->inactive=true;break;
            case 1:b->m->inactive=true;break;
            case 2:b->m->busy=1;break;
            case 3:p->m->power=0;break;
            case 4:b->m->power=0;break;
            case 5:v.erase("IOPCIConfigured");break;
            case 6:v.erase("IOPCIResourced");break;
            case 7:v["pcidebug"]=&q.path;break;
            case 8:v["class-code"]=kOSBooleanTrue;break;
            case 9:v["IOPCITunnelled"]=kOSBooleanTrue;break;
            case 10:v["IOPCIHotPlug"]=kOSBooleanTrue;break;
            case 11:v["PCI-Thunderbolt"]=kOSBooleanTrue;break;
            case 12:v[Budget036::tag]=kOSBooleanTrue;break;
            case 13:v["IOPCIHPType"]=kOSBooleanTrue;break;
            case 14:v["ranges"]=&q.flag;break;
            case 15:v["assigned-addresses"]=kOSBooleanTrue;break;
            case 16:v["device-id"]=q.fabric.word(0);break;
            case 17:b->m->provider=&q.controller;break;
            case 18:p->m->entry=0;break;
            case 19:p->fn^=1;break;
            case 20:p->m->entry=b->m->entry;break;
        }
        assert(q.ctl.setProperties(&q.d)!=0 && q.phase()==Phase::Ended && !q.pci.mappings);
        assert(changes.empty() && requests.empty() && q.pci.writes.empty());
    });
    for(unsigned j=0;j<16;++j)exercise([&](Rack &q){
        q.cold();
        auto &f=q.fabric;
        switch(j){
            case 0:q.bridge[0].m->children.push_back(&q.pci);break;
            case 1:q.p[0].m->children.push_back(&q.bridge[1]);break;
            case 2:f.dev[5]->m->props.erase("IOPCITunnelLinkChange");break;
            case 3:f.dev[4]->m->props["IOPCIOnline"]=kOSBooleanTrue;break;
            case 4:f.dev[5]->m->props["IOPCITunnelBootDefer"]=kOSBooleanTrue;break;
            case 5:f.dev[4]->m->props[Budget036::tag]=f.raw("0100");break;
            case 6:f.dev[3]->m->props.erase(Budget036::tag);break;
            case 7:f.dev[8]->m->props.erase("assigned-addresses");break;
            case 8:f.dev[9]->m->props.erase("pcidebug");break;
            case 9:q.pci.config[16]=0xa4100004;break;
            case 10:q.bus.m->children.pop_back();break;
            case 11:f.link[6]->m->children.clear();break;
            case 12:q.pp.m->otherParent=&q.controller;break;
            case 13:q.pci.m->otherParent=&q.ctl;break;
            case 14:f.link[3]->m->otherParent=f.dev[1];break;
            case 15:f.dev[4]->m->props["ranges"]=f.dev[5]->m->props["ranges"];break;
        }
        assert(q.ctl.setProperties(&q.d)!=0 && q.phase()==Phase::Ended);
        assert(!q.pci.mappings && q.pci.writes.empty() && requests.empty());
    });
    for(unsigned moment=0;moment<3;++moment)for(unsigned j=0;j<4;++j)exercise([&](Rack &q){
        auto change=[&](){
            switch(j){
            case 0:q.p[0].m->entry+=1000;break;
            case 1:q.bridge[1].m->children.push_back(&q.n);break;
            case 2:q.fabric.dev[0]->m->props["ranges"]=&q.flag;break;
            case 3:q.fabric.dev[3]->m->props.erase(Budget036::tag);break;
            }
        };
        if(!moment){
            q.cold();sleepAction=[&](){change();q.tick();};
            assert(q.ctl.setProperties(&q.d)!=0 && !q.pci.mappings && requests.empty());
        }else if(moment==1){
            q.cold();duringRegister=change;
            assert(q.ctl.setProperties(&q.d)!=0 && q.pci.mappings==1 &&
                std::find(requests.begin(),requests.end(),3)==requests.end());
        }else{
            q.arm();change();q.h.setPowerState(3,&q.h);q.tick();
        }
        assert(q.phase()==Phase::Ended && !q.number("ASMPollEntered") && changes.empty());
        assert(q.pci.writes.empty() && !q.number("ASMPollWrites") && !q.number("ASMPCIRetained"));
    });
    exercise([](Rack &q){
        q.cold();q.d.m->props.clear();q.d.m->props["ASMPollWake035"]=kOSBooleanTrue;
        assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument && requests.empty() && !q.pci.mappings);
    });
    printf("036: %u payload bit flips and %u graph, identity, stage and prior-layout fixtures passed.\n",n,checks-before);
}
