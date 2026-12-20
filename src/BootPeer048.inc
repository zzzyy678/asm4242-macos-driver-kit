// A firmware-established tunnel is already in use. Before the two host
// adapters publish, compare both planes against the pre-wake observation.
// No link changes, PCI configuration reads, bus scans, or new paths here.
__attribute__((noinline)) static bool bootChild048(IOPCIDevice *p,unsigned i,
        const Scope038::Witness048 &w,Scope038::Tree073 &tree){
    uint32_t link=0,slot=0,signature[4]{};
    U bridge=0;
    return i<2 && (w.mask&(1u<<i)) && p && p->getRegistryEntryID()==w.host.values[4+i] &&
        !p->isInactive() && !p->getBusyState() && p->getPowerState()==2 &&
        Scope038::check053(p,4+i,true) && Scope038::activeStatus048(p,link,slot) &&
        link==w.link[i] && slot==w.slot[i] &&
        Scope038::bridgeOnly048(p,bridge,w.children[i],signature) && bridge==w.bridges[i] &&
        signature[0]==w.vendor[i] && signature[1]==w.device[i] && signature[2]==w.classCode[i] &&
        signature[3]==w.revision[i] && tree.attached048(p,i,w.children[i]);
}
__attribute__((noinline)) static bool bootPCI048(IOPCIDevice *uhi,const Poll029::Reservation &res,unsigned i){
    Scope038::Witness048 w{};
    Scope038::Pair073 original{};
    if(i>=2 || !res.attachedSnapshot(w) || !(w.mask&(1u<<i)) ||
       !res.still061(uhi,false,original) || res.departed048())return false;
    Parents chain(uhi);
    chain.next();chain.next();auto bus=chain.next();
    if(!bus || bus->getRegistryEntryID()!=res.identity(11))return false;
    List list(bus);
    Scope038::Tree073 tree{};
    unsigned seen=0;
    while(auto obj=list.next()){
        auto p=OSDynamicCast(IOPCIDevice,obj);
        if(!p)return false;
        unsigned n=p->getDeviceNumber();
        if(n>=4 || (seen&(1u<<n)) || p->getFunctionNumber() ||
           p->getRegistryEntryID()!=res.identity(4+n))return false;
        seen|=1u<<n;
        if(n>=2)continue;
        if(w.mask&(1u<<n)){
            if(!bootChild048(p,n,w,tree))return false;
        }else{
            U bridge=0;
            if(!Scope038::bridgeOnly048(p,bridge) || bridge!=w.bridges[n] ||
               !tree.read(p,n,false) || !quietPort065(p))return false;
        }
    }
    return seen==15 && list.end() && chain.valid() && tree.later078(original,res.identity(3),w.mask,0,0,&w);
}

// Called only after the boot lane was observed empty. A logical eject, a
// missing iterator, or stale cached link status alone cannot retire a peer.
// No PCI configuration reads from the controller timer.
__attribute__((noinline)) static bool bootVacant048(IOPCIDevice *uhi,const Poll029::Reservation &res,
        const Host &base,unsigned side){
    if(side>1 || !gIODTPlane || !uhi || uhi->isInactive() || !res.peerAtBoot(side) ||
       uhi->getRegistryEntryID()!=res.identity(17) || base.slot!=side+1)return false;
    Parents chain(uhi);
    chain.next();chain.next();auto bus=chain.next();
    if(!bus || bus->getRegistryEntryID()!=res.identity(11))return false;
    List ports(bus);unsigned seen=0;
    while(auto obj=ports.next()){
        auto p=OSDynamicCast(IOPCIDevice,obj);
        if(!p)return false;
        const auto n=p->getDeviceNumber();
        if(n>=4 || (seen&(1u<<n)) || p->getFunctionNumber() ||
           p->getRegistryEntryID()!=res.identity(4+n))return false;
        seen|=1u<<n;
        if(n!=side)continue;
        Scope038::Tree073 tree{};
        U bridge=0;
        if(p->getBusyState() || p->getPowerState()!=2 || p->getProperty("IOPCIOnline") ||
           p->getProperty("IOPCITunnelBootDefer") || !absent(p) ||
           value(p,"Thunderbolt Entry ID")!=base.id[Down] ||
           !Poll029::textIs(p,"Thunderbolt Path",reverse061[n]) ||
           !tree.gone048(p,n,res.identity(3)) || !Scope038::vacantBridge048(p,bridge) ||
           bridge!=res.identity(12+n) || !connection(p,bus))return false;
    }
    return seen==15 && ports.end() && chain.valid();
}
