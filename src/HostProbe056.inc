    // Retain all six parents together until after the final decision. The
    // ordinary upstream match never enters here. No reads from a PCI device,
    // no publication, no matching action, and no lock held over a property.
    struct Path056 {
        IOService *path[7]{};
        ~Path056(){for(int i=6;i>0;--i)OSSafeReleaseNULL(path[i]);}
        bool gather(IOService *s){
            path[0]=s;
            for(unsigned i=1;i<=6;++i){
                if(!path[i-1] || path[i-1]->isInactive())return false;
                IORegistryEntry *p=path[i-1]->copyParentEntry(gIOServicePlane);
                path[i]=OSDynamicCast(IOService,p);
                if(!path[i]){OSSafeReleaseNULL(p);return false;}
            }
            return true;
        }
        bool still() const {
            for(unsigned i=0;i<=6;++i)
                if(!path[i] || path[i]->isInactive() || (i && path[i-1]->getProvider()!=path[i]))return false;
            return true;
        }
    };
    __attribute__((noinline)) bool yield056(IOService *port){
        Path056 p;
        if(!p.gather(port))return false;
        auto root=p.path[1],parent=p.path[2],controller=p.path[3],nhi=p.path[4];
        auto hal=OSDynamicCast(ASM4242PollHAL,p.path[5]);
        auto pci=OSDynamicCast(IOPCIDevice,p.path[6]);
        if(!Poll029::exact(hal,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) ||
           !pci ||
           !Poll029::exact(controller,"IOThunderboltController",0x198) ||
           !Poll029::exact(nhi,"AppleThunderboltNHI",Poll029::Q::nhiSize) ||
           !Poll029::textIs(hal,"CFBundleIdentifier","dev.zzzyy678.ASM4242CM") ||
           !Poll029::textIs(hal,"ASMPCIProfile","hold-035") ||
           !Poll029::textIs(hal,"Hardware Owner","AppleThunderboltNHI") ||
           !Poll029::textIs(pci,"acpi-path","IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P3@30000/UHI0@0") ||
           pci->getProperty("ASMNativeReady")!=kOSBooleanTrue ||
           pci->getProperty("Stage2_CM_Mode") || pci->getProperty("IOPCITunnelID"))return false;
        if(!named(root,"IOThunderboltSwitchUSB4") || !same(root,"Route String",0) ||
           !Identity085::hostUID(field037(root,"UID")) || !same(root,"Depth",0) ||
           !same(root,"Vendor ID",0x174c) || !same(root,"Device ID",0x2428) ||
           !same(root,"Upstream Port Number",5) ||
           !named(parent,"IOThunderboltPort") || !same(parent,"Adapter Type",2) ||
           !same(parent,"Port Number",5) || !same(parent,"Vendor ID",0x174c) ||
           !same(parent,"Device ID",0x2428))return false;
        auto &choice=(hal->choice078.state()!=HostChoice056::Idle && same(port,"Port Number",7))
            ?hal->choice078:hal->choice056;
        if(choice.state()!=HostChoice056::Open)return false;
        const auto slot=choice.view().slot;
        if((slot!=1 && slot!=2) || !named(port,"IOThunderboltPort") ||
           !same(this,"Adapter Type",down) || !same(port,"Adapter Type",down) ||
           !same(port,"Vendor ID",0x174c) || !same(port,"Device ID",0x2428) ||
           !same(port,"Port Number",5+slot) || !same(port,"PCI Device",slot-1) ||
           !same(port,"PCI Function",0) || port->getProperty("PCI Entry ID") ||
           port->getProperty("PCI Path") || port->getProperty("Tunnel Endpoint GUID") ||
           port->getProperty("Tunnel Endpoint Device Vendor ID") ||
           port->getProperty("Tunnel Endpoint Device Model ID"))return false;
        const auto c=controller->getRegistryEntryID(),n=nhi->getRegistryEntryID();
        const auto h=hal->getRegistryEntryID(),u=pci->getRegistryEntryID();
        const auto pid=port->getRegistryEntryID(),rid=root->getRegistryEntryID(),upstream=parent->getRegistryEntryID();
        if(!p.still() || isInactive() || getProvider()!=port)return false;
        auto &j=PortTrace037::log;
        if(j.corrupt() || j.lost() || !choice.take(slot,c,n,h,u,pid,rid,upstream,Poll029::ns()))return false;
        if(j.corrupt() || j.lost()){choice.close();return false;}
        return true;
    }
