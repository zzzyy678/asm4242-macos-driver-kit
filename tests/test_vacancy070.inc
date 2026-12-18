// Exercise the real preparatory matching path on synthetic device and
// service graphs. The expected early scope has exactly the predicted BARs.
// Never use this as proof that those BARs exist or that live links are idle.
static void vacancy070(){
    using early038::Lab;
#ifdef CONTROL070
    constexpr bool legacy=true;
#else
    constexpr bool legacy=false;
#endif
    unsigned accepted=0,declined=0,good=0,extra=0,alreadyIssued[3]{};
    for(unsigned side=0;side<2;++side)for(unsigned step=1;step<=5;++step){
        for(unsigned change=0;change<43;++change){
            if(step==1 && change>=40)continue; // ID change / disappearance need a prior reading
            Lab env;
            auto &q=env.q;
            auto &p=q.p[side];auto &bridge=q.bridge[side];
            auto dt=p.m->dtChildren.at(0);
            auto other=q.p[1-side].m->dtChildren.at(0);
            auto replacement=q.fabric.object<IOPCIDevice>();
            replacement->describe("IOPCIDevice",sizeof(IOPCIDevice));
            replacement->m->entry=0x100100004ULL;replacement->m->provider=&bridge;
            replacement->m->dtParent=&p;replacement->m->props=dt->m->props;
            auto num=[&](uint64_t n){return q.fabric.object<OSNumber>(n);};
            env.nhi.m->copyHook=[&](const char *key){
                if(strcmp(key,"acpi-path") || ++env.passes!=step)return;
                auto &a=p.m->props;
                switch(change){
                  case 0:p.m->dtChildren={replacement};break; // same path, PCI nub exists before a driver
                  case 1:bridge.m->children={replacement};break; // retained service
                  case 2:p.m->dtChildren={replacement};bridge.m->children={replacement};break;
                  case 3:a["IOPCIExpressSlotStatus"]=num(64);a["IOPCIExpressLinkStatus"]=num(0x3011);break;
                  case 4:a["IOPCIExpressLinkStatus"]=num(0x3011);break;
                  case 5:a["IOPCIExpressSlotStatus"]=num(64);break;
                  case 6:a.erase("IOPCIExpressLinkStatus");break;
                  case 7:a.erase("IOPCIExpressSlotStatus");break;
                  case 8:a["IOPCIExpressLinkStatus"]=kOSBooleanTrue;break;
                  case 9:a["IOPCIExpressSlotStatus"]=kOSBooleanTrue;break;
                  case 10:a["IOPCIExpressLinkStatus"]=num(0x100001011ULL);break;
                  case 11:a["IOPCIExpressSlotStatus"]=num(0x100000000ULL);break;
                  case 12:a["Terminate Reason"]=num(0);break;
                  case 13:a["Thunderbolt Entry ID"]=num(0);break;
                  case 14:a["Thunderbolt Path"]=q.fabric.object<OSString>("");break;
                  case 15:p.m->failCopy=true;break;
                  case 16:p.m->dtChildren.clear();break;
                  case 17:p.m->dtChildren.push_back(dt);break;
                  case 18:dt->m->dtChildren.push_back(replacement);break;
                  case 19:dt->m->entry=0;break;
                  case 20:dt->m->entry=p.m->entry;break;
                  case 21:dt->m->entry=other->m->entry;break;
                  case 22:dt->m->props=other->m->props;break;
                  case 23:dt->m->props.clear();break;
                  case 24:dt->m->dtParent=&q.p[1-side];break;
                  case 25:p.m->missingIterator=gIODTPlane;break;
                  case 26:dt->m->badIterator=gIODTPlane;break;
                  case 27:p.m->badIterator=gIODTPlane;break;
                  case 28:p.m->noDTFirst=true;break;
                  case 29:p.m->children.push_back(&bridge);break;
                  case 30:p.m->children={replacement};break;
                  case 31:bridge.m->entry=0;break;
                  case 32:bridge.m->entry=q.bridge[1-side].m->entry;break;
                  case 33:bridge.m->entry=dt->m->entry;break;
                  case 34:bridge.m->inactive=true;break;
                  case 35:bridge.m->provider=&q.p[1-side];break;
                  case 36:bridge.m->otherParent=&q.p[1-side];break;
                  case 37:p.m->badIterator=gIOServicePlane;break;
                  case 38:bridge.m->missingIterator=gIOServicePlane;break;
                  case 39:bridge.m->badIterator=gIOServicePlane;break;
                  case 40:dt->m->entry+=4096;break;
                  case 41:bridge.m->entry+=4096;break;
                  case 42:p.m->children.clear();break;
                }
            };
            auto sent=step<=2?0U:step==3?1U:2U;
            env.attempt(legacy,legacy?2:sent,legacy || step==5);
            assert(!tables065 && env.passes==(legacy?5:step));
            for(auto &port:q.p)assert(!port.m->linkGetters && !port.m->slotGetters && !port.reads);
            ++alreadyIssued[env.fw.commands.size()];
            if(env.started)++accepted;else ++declined;
        }
        for(unsigned variant=0;variant<3;++variant){
            Lab env;
            auto &q=env.q;
            for(auto &p:q.p){p.m->busy=3;p.m->power=0;}
            for(auto &b:q.bridge){b.m->busy=1;b.m->power=0;}
            if(variant!=0)q.p[side].m->children.clear();
            env.nhi.m->copyHook=[&](const char *key){
                if(!strcmp(key,"acpi-path") && ++env.passes==step && variant==1)
                    q.p[side].m->children={q.bridge+side};
            };
            env.attempt(true,2,1);++good;
            for(auto &p:q.p)assert(!p.m->linkGetters && !p.m->slotGetters && !p.reads);
            assert(!tables065);
        }
    }
#ifndef CONTROL070
    for(unsigned side=0;side<2;++side)for(unsigned step=1;step<=5;++step){
        for(unsigned kind=0;kind<5;++kind){
            Lab env;
            auto &q=env.q;auto &p=q.p[side];
            auto dt=p.m->dtChildren.at(0);auto &b=q.bridge[side];
            bool changed=false;
            // Mutate after a snapshot has been made. The later walk must catch it.
            dt->m->copyHook=[&](const char *k){
                if(strcmp(k,"acpi-path") || changed || env.passes!=step)return;
                changed=true;
                switch(kind){
                    case 0:p.m->dtChildren.clear();break;
                    case 1:p.m->props["IOPCIExpressSlotStatus"]=q.fabric.object<OSNumber>(64);break;
                    case 2:b.m->children={&env.nhi};break;
                    case 3:p.m->props["Thunderbolt Entry ID"]=kOSBooleanTrue;break;
                    case 4:dt->m->dtChildren.push_back(&b);break;
                }
            };
            env.attempt(false,step<=2?0:step==3?1:2,step==5);
            assert(changed && env.passes==step && !tables065);++extra;
        }
    }
#endif
    printf("070 startup: %u accepted with faults, %u declined, commands already issued %u/%u/%u, valid %u, mid-walk refusals %u.\n",
        accepted,declined,alreadyIssued[0],alreadyIssued[1],alreadyIssued[2],good,extra);
}
