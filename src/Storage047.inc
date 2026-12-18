// A second PCIe offer is permitted only opposite a previously accepted,
// still identifiable, directly attached USB4 peer. These are registry reads.
// No interrupts, MMIO, PCI configuration access or wake requests here.
__attribute__((noinline)) static bool onlineRouter047(IO *router,IO *lane,IO *wrapper,IO *root,IO *five,
                                                      Poll029::Bridge046 &proof){
    const auto &old=proof.prior;
    if(!named(router,"IOThunderboltSwitchUSB4") || router->getRegistryEntryID()!=old.router ||
       old.wrapper!=(wrapper?wrapper->getRegistryEntryID():0) ||
       !connection(router,wrapper?wrapper:lane))return false;
    List ports(router);
    unsigned seen=0;
    while(auto port=ports.next()){
        if(++seen>63)return false;
        if(port->getRegistryEntryID()!=old.port)continue;
        Remote current{port,router,wrapper,lane,root,five};
        Peer peer{};
        if(current.observe(proof.side,peer,true)!=OK || !old.sameDevice(peer) ||
           peer.route!=old.route || port->getProperty("Terminate Reason"))return false;
        List owners(port);
        auto adapter=owners.next();
        if(!named(adapter,"AppleThunderboltPCIUpAdapter") || adapter->getProperty("Terminate Reason") ||
           value(adapter,"Adapter Type")!=upType || value(adapter,"IOProbeScore")!=4096 ||
           !Poll029::textIs(adapter,"CFBundleIdentifier","com.apple.driver.AppleThunderboltPCIUpAdapter") ||
           !List::emptyOrOnly(adapter,nullptr) || !connection(adapter,port))return false;
        proof.apple=adapter->getRegistryEntryID();
        proof.pci=value(port,"PCI Entry ID");
        if(!proof.apple || !proof.pci || proof.pci>maxID || !owners.end())return false;
    }
    return ports.end() && proof.apple && proof.pci && connection(router,wrapper?wrapper:lane);
}
__attribute__((noinline)) static bool sibling047(IO *lane,IO *root,IO *five,Poll029::Bridge046 &proof){
    List children(lane);
    auto first=children.next();
    if(!first)return children.end();
    if(named(first,"IOThunderboltXDomainLink"))
        return children.end() && remote046(lane,proof) && proof.link;
    if(!proof.prior.router || proof.expectedLane!=lane->getRegistryEntryID() ||
       proof.prior.route!=2*proof.side-1 || proof.prior.uid==proof.incoming ||
       !connection(lane,root))return false;
    if(proof.prior.wrapper){
        if(!named(first,"IOThunderboltPort"))return false;
        List nested(first);
        auto router=nested.next();
        if(!onlineRouter047(router,lane,first,root,five,proof) || !nested.end())return false;
    }else if(!onlineRouter047(first,lane,nullptr,root,five,proof))return false;
    return children.end() && connection(lane,root);
}
__attribute__((noinline)) static bool onlinePCI047(IOPCIDevice *p,IO *link,Poll029::Bridge046 &proof){
    if(!p || !link || p->getProperty("IOPCIOnline")!=kOSBooleanTrue ||
       p->getProperty("IOPCITunnelBootDefer") || !absent(p))return false;
    List devices(link);
    auto device=OSDynamicCast(IOPCIDevice,devices.next());
    if(!device || device->getRegistryEntryID()!=proof.pci || device->isInactive() ||
       device->getProperty("IOPCITunnelled")!=kOSBooleanTrue || value(device,"IOPCIHPType")!=0x30 ||
       device->getProperty("Terminate Reason") || value(device,"Thunderbolt Entry ID")!=proof.prior.port ||
       !connection(device,link))return false;
    OSObject *raw=device->copyProperty("Tunnel Endpoint GUID");
    auto guid=OSDynamicCast(OSData,raw);
    const bool match=guid && guid->getLength()==sizeof(U) && guid->isEqualTo(&proof.prior.uid,sizeof(U));
    OSSafeReleaseNULL(raw);
    if(!match || !gIODTPlane)return false;
    OSIterator *it=p->getChildIterator(gIODTPlane);
    if(!it)return false;
    const bool only=it->getNextObject()==device && !it->getNextObject() && it->isValid();
    it->release();
    return only && connection(device,link) && devices.end() && connection(link,p);
}
