    // Called after the same successful claim as in the 035 hold. Identity
    // failures are diagnostics only and can never release the client.
    PortTrace037::Ticket ticket{};
    static uint64_t field037(IOService *s,const char *key){
        if(!s || s->isInactive())return PortTrace037::missing;
        OSObject *o=s->copyProperty(key);
        auto n=OSDynamicCast(OSNumber,o);
        uint64_t result=n?n->unsigned64BitValue():PortTrace037::missing;
        OSSafeReleaseNULL(o);
        return result;
    }
    static void inspect037(IOService *port,unsigned type,uint64_t *out){
        using namespace PortTrace037;
        out[Port]=field037(port,"Port Number");
        out[PortVendor]=field037(port,"Vendor ID");
        out[PortDevice]=field037(port,"Device ID");
        Ancestor chain(port);
        auto router=chain.next();
        if(!named(router,"IOThunderboltSwitchUSB4"))return;
        out[Flags]|=Router;
        out[Switch]=router->getRegistryEntryID();
        out[UID]=field037(router,"UID");
        out[Route]=field037(router,"Route String");
        out[Depth]=field037(router,"Depth");
        out[SwitchVendor]=field037(router,"Vendor ID");
        out[SwitchDevice]=field037(router,"Device ID");
        out[Upstream]=field037(router,"Upstream Port Number");
        if(type==up){
            auto lane=chain.next();
            if(!named(lane,"IOThunderboltPort") || !same(lane,"Adapter Type",1))return;
            // A remote switch may have its own physical upstream port
            // between it and the host lane. Report the actual shape.
            auto firstID=lane->getRegistryEntryID();
            auto first=field037(lane,"Port Number");
            auto parent=chain.next();
            if(named(parent,"IOThunderboltPort") && same(parent,"Adapter Type",1)){
                if(first!=1)return;
                out[Flags]|=Wrapper;
                firstID=parent->getRegistryEntryID();
                first=field037(parent,"Port Number");
                parent=chain.next();
            }
            out[Lane]=first;
            out[LaneEntry]=firstID;
            out[Flags]|=LaneSeen;
            router=parent;
        }
        if(!named(router,"IOThunderboltSwitchUSB4") || !same(router,"Route String",0) ||
           !Identity085::hostUID(field037(router,"UID")) || !same(router,"Depth",0) ||
           !same(router,"Vendor ID",0x174c) || !same(router,"Device ID",0x2428))return;
        out[Host]=router->getRegistryEntryID();
        out[Flags]|=Root;
        auto host=chain.next();
        if(!named(host,"IOThunderboltPort") || !same(host,"Adapter Type",2) ||
           !same(host,"Port Number",5))return;
        auto manager=chain.next();
        if(!Poll029::exact(manager,"IOThunderboltController",0x198))return;
        out[Controller]=manager->getRegistryEntryID();
        out[Flags]|=Manager;
    }
    __attribute__((noinline)) void traceStart037(IOService *s,unsigned type){
        using namespace PortTrace037;
        auto &history=PortTrace037::log;
        const unsigned slot=history.reserve();
        if(slot==limit)return;
        U *out=history.rows[slot].value;
        out[Time]=Poll029::ns();
        out[Client]=getRegistryEntryID();
        out[Provider]=s->getRegistryEntryID();
        out[Type]=type;
        out[Flags]=Acquired;
        inspect037(s,type,out);
        if(!isInactive() && !s->isInactive() && getProvider()==s)out[Flags]|=SameProvider;
        history.commit(slot,PortTrace037::Start);
        ticket.publish(history,slot);
    }
    __attribute__((noinline)) void traceStop037(){
        ticket.close(PortTrace037::log,Poll029::ns());
    }
