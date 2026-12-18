// Check the locally bound Apple driver and the XDomain network protocol.
// Peer vendor, product, domain UUID, name, cable speed and OS are immaterial.
static bool networkFlags046(IO *s,uint32_t &bits){
    const U f=value(s,"Protocol Settings");
    bits=uint32_t(f);
    return !(bits&~0x80000003U) && (f==bits || ((bits>>31) && (f>>32)==0xffffffffU));
}
static bool appleIP046(IO *n,const char *kind){
    return named(n,kind) && absent(n) &&
           Poll029::textIs(n,"CFBundleIdentifier","com.apple.driver.AppleThunderboltIP");
}
__attribute__((noinline)) static bool remote046(IO *p,Poll029::Bridge046 &out){
    List links(p);
    auto link=links.next();
    if(!link)return links.end();
    if(!named(link,"IOThunderboltXDomainLink") || !absent(link))return false;
    List services(link);
    unsigned count=0;
    while(auto svc=services.next()){
        if(++count>32 || !named(svc,"IOThunderboltXDomainService") || !absent(svc))return false;
        if(!Poll029::textIs(svc,"Service Key","network")){
            OSObject *key=svc->copyProperty("Service Key");
            const bool known=OSDynamicCast(OSString,key)!=nullptr;
            OSSafeReleaseNULL(key);
            if(!known || !List::emptyOrOnly(svc,nullptr))return false;
            continue;
        }
        if(out.service || !networkFlags046(svc,out.remote) || value(svc,"Protocol ID")!=1 ||
           value(svc,"Protocol Version")!=1 || value(svc,"Protocol Revision")!=1)return false;
        List senders(svc);
        auto tx=senders.next();
        if(!appleIP046(tx,"AppleThunderboltIPTransmitter") ||
           value(tx,"Thunderbolt IP Transmitter State")!=1 || !List::emptyOrOnly(tx,nullptr))return false;
        out.service=svc->getRegistryEntryID();out.transmitter=tx->getRegistryEntryID();
        if(!out.service || !connection(tx,svc) || !senders.end() || !connection(svc,link))return false;
    }
    out.lane=p->getRegistryEntryID();out.link=link->getRegistryEntryID();
    return out.link && out.service && services.end() && connection(link,p) && links.end();
}
__attribute__((noinline)) static bool local046(IO *controller,Poll029::Bridge046 &out){
    List nodes(controller);
    while(auto local=nodes.next()){
        if(!named(local,"IOThunderboltLocalNode"))continue;
        if(out.local)return false;
        out.local=local->getRegistryEntryID();
        List clients(local);
        unsigned count=0;
        while(auto client=clients.next()){
            if(++count>8)return false;
            if(!named(client,"AppleThunderboltIPService"))continue;
            if(out.ip || !appleIP046(client,"AppleThunderboltIPService") ||
               !networkFlags046(client,out.offered) || !connection(client,local))return false;
            out.ip=client->getRegistryEntryID();
        }
        if(!clients.end() || !connection(local,controller))return false;
    }
    return nodes.end() && out.valid();
}

// Observe disappearance on the previous lane, never scan PCI from a timer.
// The reference IDs come from the immutable, empty-controller baseline.
__attribute__((noinline)) static bool emptyLane046(IO *controller,const Host &base){
    if(controller->getRegistryEntryID()!=base.id[Manager])return false;
    List roots(controller);
    unsigned rootCount=0;
    while(auto port=roots.next()){
        if(++rootCount>8)return false;
        if(port->getRegistryEntryID()!=base.id[Upstream])continue;
        List switches(port);
        auto root=switches.next();
        if(!named(root,"IOThunderboltSwitchUSB4") || root->getRegistryEntryID()!=base.id[Root])return false;
        List lanes(root);
        bool seen=false;
        unsigned laneCount=0;
        while(auto lane=lanes.next()){
            if(++laneCount>63)return false;
            if(lane->getRegistryEntryID()!=base.id[Lane])continue;
            if(seen || !named(lane,"IOThunderboltPort") || !List::emptyOrOnly(lane,nullptr) ||
               !connection(lane,root))return false;
            seen=true;
        }
        if(!seen || !lanes.end() || !connection(root,port) || !switches.end() ||
           !connection(port,controller))return false;
        while(roots.next())if(++rootCount>8)return false;
        return roots.end();
    }
    return false;
}
