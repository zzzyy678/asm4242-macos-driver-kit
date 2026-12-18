// Only for the five startup observations before publication to the Apple
// driver. The firmware may have built a route even when IOPP has no child.
// On this board a port with no PCI device has one firmware placeholder.
// An unplug can remove the placeholder. Do not require it for a reconnect.
// Neither registry plane is locked across reads. Fail on observed changes,
// never infer that an unchanged cached link proves physical disconnection.
class Vacancy070 final {
    friend class Tree073;
    friend class Scope;
    U ids[4]{};
    unsigned departed=0;
    U expected[2]{},origin[2]{},upstream=0;
    unsigned rebound=0;
    Live048 last{};
    // Keep only the first failed observation on this match's stack. Never
    // query a link getter or retry a read to fill a diagnostic field.
    const char *failure=nullptr;
    unsigned port=0;
    bool refuse(unsigned side,const char *why){
        if(!failure){failure=why;port=side+1;}
        return false;
    }
    static bool parent048(IOPCIDevice *pci,U id){
        if(!gIODTPlane || !id)return false;
        IORegistryEntry *raw=pci->copyParentEntry(gIODTPlane);
        auto p=OSDynamicCast(IOPCIDevice,raw);
        bool ok=p && !p->isInactive() && p->getRegistryEntryID()==id;
        OSSafeReleaseNULL(raw);
        return ok;
    }
    static bool parentIs(IORegistryEntry *child,IOPCIDevice *pci){
        IORegistryEntry *p=child->copyParentEntry(gIODTPlane);
        bool ok=p && p==pci;
        OSSafeReleaseNULL(p);
        return ok;
    }
    __attribute__((noinline)) bool properties(IOPCIDevice *pci,unsigned side){
        OSDictionary *snapshot=pci->dictionaryWithProperties();
        if(!snapshot)return refuse(side,"snapshot");
        // Direct property lookup on this device can perform link I/O.
        // A serializer in place of a number makes the port unverifiable.
        auto slot=OSDynamicCast(OSNumber,snapshot->getObject("IOPCIExpressSlotStatus"));
        auto link=OSDynamicCast(OSNumber,snapshot->getObject("IOPCIExpressLinkStatus"));
        const char *why=(!slot || !link)?"missing-status":
            slot->unsigned64BitValue()!=0?"slot":
            link->unsigned64BitValue()!=0x1011?"link":nullptr;
        const bool clear=!why &&
            snapshot->getObject("IOPCIConfigured")==kOSBooleanTrue &&
            snapshot->getObject("IOPCIResourced")==kOSBooleanTrue &&
            snapshot->getObject("IOPCITunnelLinkChange")==kOSBooleanTrue &&
            !snapshot->getObject("IOPCIOnline") && !snapshot->getObject("IOPCITunnelBootDefer") &&
            !snapshot->getObject("Terminate Reason") && !snapshot->getObject("assigned-addresses") &&
            !snapshot->getObject("Thunderbolt Entry ID") && !snapshot->getObject("Thunderbolt Path");
        snapshot->release();
        return clear || refuse(side,why?why:"port-properties");
    }
    static bool empty(OSIterator *it){
        if(!it)return false;
        bool ok=!it->getNextObject() && it->isValid();
        it->release();
        return ok;
    }
    __attribute__((noinline)) static bool placeholder(IOPCIDevice *pci,unsigned side,U &id){
        constexpr const char *expected[]={
            "IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P0@0/UP0D@0",
            "IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P1@10000/UP1D@0"
        };
        IORegistryEntry *dt=pci->copyChildEntry(gIODTPlane);
        if(!dt)return false;
        OSIterator *it=pci->getChildIterator(gIODTPlane);
        bool ok=it && it->getNextObject()==dt && !it->getNextObject() && it->isValid() &&
            !strcmp(dt->getMetaClass()->getClassName(),"IORegistryEntry") && parentIs(dt,pci);
        OSSafeReleaseNULL(it);
        if(ok){
            OSObject *raw=dt->copyProperty("acpi-path");
            auto path=OSDynamicCast(OSString,raw);
            ok=path && path->isEqualTo(expected[side]) &&
                empty(dt->getChildIterator(gIODTPlane)) && parentIs(dt,pci);
            OSSafeReleaseNULL(raw);
            if(ok)id=dt->getRegistryEntryID();
        }
        dt->release();
        return ok && id;
    }
    __attribute__((noinline)) static bool service(IOPCIDevice *pci,U &id){
        OSIterator *it=pci->getChildIterator(gIOServicePlane);
        if(!it)return false;
        bool ok=true;
        if(auto obj=it->getNextObject()){
            auto pp=OSDynamicCast(IOService,obj);
            ok=pp && !pp->isInactive() && pp->getProvider()==pci &&
                !strcmp(pp->getMetaClass()->getClassName(),"IOPCI2PCIBridge");
            if(ok){
                IORegistryEntry *parent=pp->copyParentEntry(gIOServicePlane);
                ok=parent && parent==pci && empty(pp->getChildIterator(gIOServicePlane)) &&
                    pp->getProvider()==pci && !pp->isInactive();
                OSSafeReleaseNULL(parent);
                if(ok){id=pp->getRegistryEntryID();ok=id && !it->getNextObject();}
            }
        }
        ok=ok && it->isValid();
        it->release();
        return ok;
    }
public:
    __attribute__((noinline)) bool observe(IOPCIDevice *pci,unsigned side){
        if(!pci || side>1 || pci->isInactive() || !gIODTPlane)return false;
        U dt=0,pp=0;
        if(departed && !parent048(pci,upstream))return refuse(side,"parent-changed");
        if(departed&(1u<<side)){
            U currentBridge=0;
            if(!ids[side] || !origin[side] || pci->getRegistryEntryID()!=expected[side] ||
               !empty048(pci,side,true,&last,&currentBridge) || !currentBridge)
                return refuse(side,"departure-changed");
            const unsigned bit=1u<<side;
            if(!(rebound&bit)){ids[side+2]=currentBridge;rebound|=bit;}
            else if(ids[side+2]!=currentBridge)return refuse(side,"bridge-changed");
            return true;
        }
        if(!properties(pci,side))return false;
        if(!placeholder(pci,side,dt))return refuse(side,"placeholder");
        if(!service(pci,pp))return refuse(side,"service-tree");
        if(pci->isInactive())return refuse(side,"inactive");
        // An IOPP may start during early match. Once seen, it must remain.
        if((ids[side] && ids[side]!=dt) || (ids[side+2] && ids[side+2]!=pp))
            return refuse(side,"changed-entry");
        ids[side]=dt;
        ids[side+2]=pp;
        return true;
    }
    bool distinct(const Stamp &s)const{
        if(!ids[0] || !ids[1])return false;
        for(unsigned i=0;i<4;++i)if(ids[i]){
            for(unsigned j=0;j<i;++j)if(ids[j]==ids[i])return false;
            for(U x:s.values)if(x==ids[i])return false;
        }
        return true;
    }
};
