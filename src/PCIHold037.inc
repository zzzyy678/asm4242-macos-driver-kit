// An ordinary IOService client in the same category as Apple's PCI adapters.
// The host's two down adapters let us check binding with no cable. The actual
// gate against path construction is the upstream adapter at a remote router.
// A failed match has no veto over other drivers. This experimental profile
// does not authorise storage testing, even if both host clients are present.
class ASM4242PCIHold final : public IOService {
    OSDeclareDefaultStructors(ASM4242PCIHold)
    static constexpr unsigned down=0x100101U,up=0x100102U;
    static bool named(IOService *s,const char *name){
        return s && !s->isInactive() && !strcmp(s->getMetaClass()->getClassName(),name);
    }
    static bool same(IOService *s,const char *key,uint64_t value){
        OSObject *obj=s->copyProperty(key);
        const auto num=OSDynamicCast(OSNumber,obj);
        const bool ok=num && num->unsigned64BitValue()==value;
        OSSafeReleaseNULL(obj);
        return ok;
    }
    // Take a reference for every ancestor traversed. A router can detach
    // concurrently. Do not keep pointers across probe, start or a disconnect.
    class Ancestor {
        IOService *cursor;
    public:
        explicit Ancestor(IOService *s):cursor(s){cursor->retain();}
        ~Ancestor(){OSSafeReleaseNULL(cursor);}
        Ancestor(const Ancestor &)=delete;
        Ancestor &operator=(const Ancestor &)=delete;
        IOService *next(){
            if(!cursor || cursor->isInactive())return nullptr;
            IORegistryEntry *parent=cursor->copyParentEntry(gIOServicePlane);
            cursor->release();
            cursor=OSDynamicCast(IOService,parent);
            if(!cursor && parent)parent->release();
            return cursor && !cursor->isInactive()?cursor:nullptr;
        }
    };
    static bool controller(Ancestor &chain,IOService *c){
        if(!Poll029::exact(c,"IOThunderboltController",0x198) ||
           !Poll029::exact(chain.next(),"AppleThunderboltNHI",Poll029::Q::nhiSize))return false;
        auto h=chain.next();
        auto hal=OSDynamicCast(ASM4242PollHAL,h);
        if(!Poll029::exact(hal,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) ||
           !Poll029::textIs(hal,"CFBundleIdentifier","dev.zzzyy678.ASM4242CM") ||
           !Poll029::textIs(hal,"ASMPCIProfile","hold-035") ||
           !Poll029::textIs(hal,"Hardware Owner","AppleThunderboltNHI"))return false;
        auto p=chain.next();
        auto pci=OSDynamicCast(IOPCIDevice,p);
        return pci && pci->getProperty("ASMNativeReady")==kOSBooleanTrue &&
            !pci->getProperty("Stage2_CM_Mode") && !pci->getProperty("IOPCITunnelID") &&
            Poll029::textIs(pci,"acpi-path","IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P3@30000/UHI0@0");
    }
    unsigned matchPort(IOService *port){
        if(!named(port,"IOThunderboltPort") || getProvider()!=port || isInactive())return 0;
        Ancestor chain(port);
        if(same(this,"Adapter Type",down) && same(port,"Adapter Type",down)){
            if(!(same(port,"Port Number",6) || same(port,"Port Number",7)) ||
               !same(port,"Vendor ID",0x174c) || !same(port,"Device ID",0x2428))return 0;
            auto root=chain.next();
            if(!named(root,"IOThunderboltSwitchUSB4") || !same(root,"Route String",0) ||
               !same(root,"Vendor ID",0x174c) || !same(root,"Device ID",0x2428))return 0;
            auto host=chain.next();
            if(!named(host,"IOThunderboltPort") || !same(host,"Adapter Type",2) ||
               !same(host,"Port Number",5))return 0;
            auto c=chain.next();
            return controller(chain,c)?down:0;
        }
        if(!same(this,"Adapter Type",up) || !same(port,"Adapter Type",up))return 0;
        // The number of IOService ancestors depends on router depth. Accept
        // any upstream PCI adapter on this one controller, not just this SSD.
        for(unsigned i=0;i<32;++i){
            auto parent=chain.next();
            if(!parent)return 0;
            if(named(parent,"IOThunderboltController"))
                return controller(chain,parent)?up:0;
        }
        return 0;
    }
#include "PortWatch037.inc"
#include "HostProbe056.inc"
#include "PeerProbe061.inc"
#include "Rebind067.inc"
public:
    IOService *probe(IOService *s,SInt32 *score) override {
        if(!score)return nullptr;
        const unsigned type=matchPort(s);
        if(!type){
            if(!protect061(s))return nullptr;
        }else if((type==down && yield056(s)) || (type==up && yield061(s)))return nullptr;
        bind067(s,type?type:up);
        *score=16384;
        return this;
    }
    bool start(IOService *s) override {
        bool drift=false;
        const auto type=startType067(s,drift);
        type067=0;
        if(!type || !IOService::start(s))return false;
        if(drift)setProperty("ASM067ReattachedHold",uint64_t(type),32);
        // Reporting failure must not drop a successfully claimed port.
        setProperty("ASMPCIHoldActive",uint64_t(type),32);
        traceStart037(s,type);
        registerService(kIOServiceAsynchronous);
        return true;
    }
    void stop(IOService *s) override {
        traceStop037();
        IOService::stop(s);
    }
};
OSDefineMetaClassAndStructors(ASM4242PCIHold,IOService)
