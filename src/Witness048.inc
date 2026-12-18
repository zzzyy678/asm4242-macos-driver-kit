    // The initial online encounter only starts observation. Wait for both
    // registry planes to show the same actual tunnel on two successive polls.
    __attribute__((noinline)) static bool capture048(IOPCIDevice *nhi,unsigned mask,Witness048 &w,IOService *ownerHAL=nullptr){
        if(!nhi || mask>3 || !gIODTPlane || nhi->isInactive() ||
           (ownerHAL?!nhi->isOpen(ownerHAL):nhi->isOpen()) ||
           nhi->getBusyState() || !measure(nhi,w.host,nullptr,mask,true))return false;
        Chain chain(nhi);
        if(!chain.up() || !chain.up())return false;
        auto owner=chain.up();
        if(!owner || owner->getRegistryEntryID()!=w.host.values[11])return false;
        OSIterator *ports=owner->getChildIterator(gIOServicePlane);
        if(!ports)return false;
        unsigned seen=0;
        bool ok=true;
        while(auto next=ports->getNextObject()){
            auto p=OSDynamicCast(IOPCIDevice,next);
            if(!p || p->isInactive() || p->getProvider()!=owner){ok=false;break;}
            unsigned i=p->getDeviceNumber();
            if(i>3 || seen&(1u<<i) || p->getRegistryEntryID()!=w.host.values[4+i]){ok=false;break;}
            seen|=1u<<i;
            if(i>=2)continue;
            bool present=mask&(1u<<i);
            if(!Vacancy070::parent048(p,w.host.values[3]) || p->getBusyState() || p->getPowerState()!=2 || !check053(p,4+i,true) ||
               p->getProperty("Thunderbolt Entry ID") || p->getProperty("Thunderbolt Path") ||
               p->getProperty("Terminate Reason")){ok=false;break;}
            if(present){
                IORegistryEntry *dt=p->copyChildEntry(gIODTPlane);
                auto dev=OSDynamicCast(IOPCIDevice,dt);
                OSIterator *it=p->getChildIterator(gIODTPlane);
                uint32_t dtSignature[4]{},serviceSignature[4]{};
                ok=dev && !dev->isInactive() && it && it->getNextObject()==dt &&
                    !it->getNextObject() && it->isValid() && Vacancy070::parentIs(dt,p) &&
                    endpoint048(dev,dtSignature) && activeStatus048(p,w.link[i],w.slot[i]) &&
                    (w.children[i]=dev->getRegistryEntryID())!=0 &&
                    bridgeOnly048(p,w.bridges[i],w.children[i],serviceSignature) &&
                    dtSignature[0]==serviceSignature[0] && dtSignature[1]==serviceSignature[1] &&
                    dtSignature[2]==serviceSignature[2] && dtSignature[3]==serviceSignature[3] &&
                    (w.emptyBridges[i]=w.bridges[i])!=0 && !dev->isInactive() &&
                    p->getProperty("IOPCIOnline")==kOSBooleanTrue;
                if(ok){
                    w.vendor[i]=dtSignature[0];w.device[i]=dtSignature[1];
                    w.classCode[i]=dtSignature[2];w.revision[i]=dtSignature[3];
                }
                OSSafeReleaseNULL(it);OSSafeReleaseNULL(dt);
            }else{
                Vacancy070 empty{};
                ok=empty.observe(p,i) && empty.ids[i+2]!=0;
                if(ok){w.children[i]=empty.ids[i];w.bridges[i]=w.emptyBridges[i]=empty.ids[i+2];}
            }
            if(!ok || p->isInactive() || p->getProvider()!=owner){ok=false;break;}
        }
        ok=ok && seen==15 && ports->isValid() && !owner->isInactive();
        ports->release();
        if(!ok)return false;
        for(unsigned i=0;i<2;++i){
            for(U v:w.host.values)if(v==w.children[i] || v==w.bridges[i])return false;
            for(unsigned j=0;j<2;++j)if(w.children[i]==w.bridges[j])return false;
        }
        w.mask=mask;
        return w.children[0]!=w.children[1] && w.bridges[0]!=w.bridges[1];
    }
    void after048(const Witness048 &prior){
        pinned=prior.host;
        vacancy.departed=prior.mask;
        vacancy.upstream=prior.host.values[3];
        for(unsigned i=0;i<2;++i){
            vacancy.expected[i]=prior.host.values[4+i];
            vacancy.ids[i]=prior.children[i];
            vacancy.ids[2+i]=prior.emptyBridges[i];
            vacancy.origin[i]=prior.bridges[i];
        }
    }
    // While waiting, use only the two registry planes. A new child or a
    // different bridge for either socket permanently invalidates the witness.
    enum Occupancy048 { Unknown, Present, Gone, Replaced, Arrived };
    __attribute__((noinline)) static Occupancy048 track048(IOPCIDevice *nhi,Witness048 &w,unsigned *arrivedOut=nullptr){
        if(!nhi || !gIODTPlane || nhi->isInactive() || nhi->isOpen() ||
           nhi->getRegistryEntryID()!=w.host.values[13])return Replaced;
        Chain chain(nhi);
        if(!chain.up() || !chain.up())return Unknown;
        auto owner=chain.up();
        if(!owner || owner->isInactive())return Unknown;
        if(owner->getRegistryEntryID()!=w.host.values[11])return Replaced;
        OSIterator *ports=owner->getChildIterator(gIOServicePlane);
        if(!ports)return Unknown;
        Occupancy048 state=Gone;
        unsigned arrived=0;
        unsigned seen=0;
        while(auto next=ports->getNextObject()){
            auto p=OSDynamicCast(IOPCIDevice,next);
            if(!p || p->isInactive() || p->getProvider()!=owner){state=Unknown;break;}
            unsigned i=p->getDeviceNumber();
            if(i>=4 || seen&(1u<<i) || p->getRegistryEntryID()!=w.host.values[4+i]){state=Replaced;break;}
            seen|=1u<<i;
            if(i>=2)continue;
            IORegistryEntry *dt=p->copyChildEntry(gIODTPlane);
            const bool different=dt && dt->getRegistryEntryID()!=w.children[i];
            const bool present=dt!=nullptr;
            const U child=dt?dt->getRegistryEntryID():0;
            OSSafeReleaseNULL(dt);
            if(different && (w.mask&(1u<<i))){state=Replaced;break;}
            bool online=p->getProperty("IOPCIOnline")!=nullptr;
            const bool occupied=w.mask&(1u<<i);
            if(!occupied && online){
                U bridge=0;
                if(!child || !bridgeOnly048(p,bridge,child) || bridge!=w.bridges[i]){state=Replaced;break;}
                arrived|=1u<<i;state=Arrived;continue;
            }
            if(occupied && (present || online)){
                U bridge=0;
                if(!bridgeOnly048(p,bridge,w.children[i]) || bridge!=w.bridges[i]){
                    state=Unknown;break;
                }
                state=Present;
                continue;
            }
            U bridge=0;
            Live048 live{};
            if(occupied){
                if(!empty048(p,i,false,&live,&bridge)){state=Unknown;break;}
                w.emptyBridges[i]=bridge;
                if(!bridge){state=Unknown;break;}
            }else if(!bridgeOnly048(p,bridge)){state=Unknown;break;}
            if(!occupied && bridge!=w.bridges[i]){state=Replaced;break;}
        }
        if(state!=Replaced && (seen!=15 || !ports->isValid() || owner->isInactive() ||
            nhi->getBusyState() || nhi->isInactive()))state=Unknown;
        ports->release();
        if(state!=Replaced && arrived){if(arrivedOut)*arrivedOut=arrived;state=Arrived;}
        return state;
    }
    // After the boot witness has been offered to Apple, watch only registry
    // occupancy while the NHI may be open. PCI configuration reads remain
    // deferred until Apple closes the provider and the full departure proof
    // can run through empty048().
    __attribute__((noinline)) static Occupancy048 observe048(IOPCIDevice *nhi,const Witness048 &w){
        if(!nhi || !w.complete() || !gIODTPlane || nhi->isInactive() ||
           nhi->getRegistryEntryID()!=w.host.values[13])return Replaced;
        Chain chain(nhi);
        if(!chain.up() || !chain.up())return Unknown;
        auto owner=chain.up();
        if(!owner || owner->isInactive())return Unknown;
        if(owner->getRegistryEntryID()!=w.host.values[11])return Replaced;
        OSIterator *ports=owner->getChildIterator(gIOServicePlane);
        if(!ports)return Unknown;
        Occupancy048 state=Gone;
        unsigned seen=0;
        while(auto next=ports->getNextObject()){
            auto p=OSDynamicCast(IOPCIDevice,next);
            if(!p || p->isInactive() || p->getProvider()!=owner){state=Unknown;break;}
            unsigned i=p->getDeviceNumber();
            if(i>=4 || (seen&(1u<<i)) || p->getRegistryEntryID()!=w.host.values[4+i]){
                state=Replaced;break;
            }
            seen|=1u<<i;
            if(i>=2)continue;
            IORegistryEntry *dt=p->copyChildEntry(gIODTPlane);
            const bool present=dt!=nullptr;
            const bool different=present && dt->getRegistryEntryID()!=w.children[i];
            OSSafeReleaseNULL(dt);
            const bool online=p->getProperty("IOPCIOnline")==kOSBooleanTrue;
            const bool occupied=w.mask&(1u<<i);
            if(different || (!occupied && online)){state=Replaced;break;}
            if(occupied && (present || online))state=Present;
        }
        if(state!=Replaced && (seen!=15 || !ports->isValid() || owner->isInactive() || nhi->isInactive()))
            state=Unknown;
        ports->release();
        return state;
    }
