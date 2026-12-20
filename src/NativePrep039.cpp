#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <IOKit/IODeviceTreeSupport.h>
#include <IOKit/pci/IOPCIDevice.h>
#include <IOKit/acpi/IOACPIPlatformDevice.h>
#include <pexpert/pexpert.h>
#include <kern/clock.h>
#include <kern/thread_call.h>
#include "Board.hpp"
#include "PrepScope039.hpp"
#include "UsbProbe.inc"
#include "InterruptPolicy.inc"

// Independent matching category. Do not take ownership of Ring 0. Only
// Apple's own NHI can become the default driver in this build.
class ASM4242NativePrep : public IOService {
    OSDeclareDefaultStructors(ASM4242NativePrep)
    OSData *publishedFlags=nullptr;
    static bool eligible(IOPCIDevice *pci){
        if(!Board049::reviewed || !pci || pci->isInactive() || pci->isOpen() ||
           pci->getProperty("ASMNativeReady") || pci->getProperty("Stage2_CM_Mode"))return false;
        auto path=OSDynamicCast(OSString,pci->getProperty("acpi-path"));
        if(!path || !path->isEqualTo(Board049::paths[8]))
            return false;
        auto bus=pci->getProvider();
        auto dp=bus?OSDynamicCast(IOPCIDevice,bus->getProvider()):nullptr;
        auto parent=dp?dp->getProvider():nullptr;
        auto up=parent?OSDynamicCast(IOPCIDevice,parent->getProvider()):nullptr;
        if(!up || up->isInactive() || dp->isInactive())return false;
        bool tunnel=false,flags=false;
        uint32_t arg=0;
        if(PE_parse_boot_argn("tbtflags",&arg,sizeof(arg)))return false;
        for(IOService *p=pci;p;p=p->getProvider()){
            tunnel|=p->getProperty("IOPCITunnelID")!=nullptr;
            flags|=p->getProperty("TBTFlags")!=nullptr || p->getProperty("linkDetails")!=nullptr;
        }
        return asm_native::Board{pci->configRead32(0),pci->configRead32(8)>>8,
            dp->configRead32(0),up->configRead32(0),pci->getDeviceNumber(),
            pci->getFunctionNumber(),dp->getDeviceNumber(),dp->getFunctionNumber(),
            pci->isOpen(),tunnel,flags}.eligible();
    }
#include "Wait048.inc"
    __attribute__((noinline)) bool prepare048(IOService *owner,bool recovering){
        auto pci=OSDynamicCast(IOPCIDevice,owner);
        Scope038::Scope scope;
        if(recovering)scope.after048(prior048);
        // Record the first refusal,
        // using observations already made. Keep one compact diagnostic on the
        // NHI registry entry across failed matches. Never use it for control.
        unsigned pass=0,requests=0;
        const char *reason=nullptr;
        auto check=[&](){
            ++pass;
            if(recovering && (!allowed048(pci) || !profile048())){
                reason="stopped";return false;
            }
            if(!scope.check(pci,recovering?7:5)){reason=scope.rejection();return false;}
            if(!eligible(pci)){reason="board";return false;}
            return true;
        };
        auto refused=[&](const char *fallback){
            // No identifiers or address data. Stack storage is copied by setProperty.
            constexpr char key[]="ASM048FirstRefusal";
            if(pci && !pci->isInactive() && !pci->getProperty(key)){
                const char *why=reason?reason:fallback;
                uint8_t record[32]={1,uint8_t(pass),uint8_t(scope.rejectedPort()),uint8_t(requests)};
                for(unsigned i=0;i<sizeof(record)-5 && why[i];++i)record[4+i]=uint8_t(why[i]);
                pci->setProperty(key,static_cast<void *>(record),sizeof(record));
            }
            IOLog("ASM4242CM prep refused pass=%u port=%u reason=%s M625=%u\n",
                pass,scope.rejectedPort(),reason?reason:fallback,requests);
            return false;
        };
        if(!check()){
            refused("service-start");
            return !recovering && pass==1 && !requests && reason && !strcmp(reason,"online-property") &&
                observe048(pci,scope.rejectedPort());
        }
        if(!recovering && !IOService::start(owner))return refused("service-start");
        setProperty("ASMNativeStage","topology checked");
        if(getProperty("ASMNativeHandoff")!=kOSBooleanTrue)return !recovering;
        IORegistryEntry *sb=IORegistryEntry::fromPath(Board049::firmware);
        auto acpi=OSDynamicCast(IOACPIPlatformDevice,sb);
        const bool ready=acpi && acpi->validateObject(Board049::method)==kIOReturnSuccess &&
            asm_native::handshake([&](uint32_t command,uint32_t &reply){
                OSNumber *cmd=OSNumber::withNumber(command,32);
                OSNumber *timeout=OSNumber::withNumber(1000,32);
                OSObject *args[]={cmd,timeout},*result=nullptr;
                bool send=cmd && timeout && (!recovering || (check() && allowed048(pci)));
                if(!send && recovering && !reason)reason="departure-changed";
                if(send)++requests;
                bool ok=send && acpi->evaluateObject(Board049::method,&result,args,2)==kIOReturnSuccess;
                auto value=OSDynamicCast(OSNumber,result);
                ok=ok && value;
                if(ok)reply=value->unsigned32BitValue();
                OSSafeReleaseNULL(result);OSSafeReleaseNULL(timeout);OSSafeReleaseNULL(cmd);
                return ok;
            },check);
        OSSafeReleaseNULL(sb);
        if(recovering)field048("ASM048Requests",requests);
        if(!ready){setProperty("ASMNativeStage","firmware not ready");return refused("firmware");}
        IOSleep(50);
        if(!check() || !scope.ready(recovering?7:5))return refused("final-check");
        // Store only IDs, on the preparation service itself.
        auto stamp=scope.ids();
        auto original=scope.placeholders();
        if(!setProperty(Scope038::treeKey073,&original,sizeof(original)))return refused("tree-stamp");
        if(!setProperty(Scope038::key,&stamp,sizeof(stamp)))return refused("host-stamp");
        if(recovering){
            auto bridges=scope.bridgeIDs();
            if(!allowed048(pci) ||
               !setProperty("ASM048Bridges",static_cast<void *>(bridges.stub),sizeof(bridges.stub)) ||
               !setProperty("ASM048Departed",static_cast<void *>(&prior048.mask),sizeof(prior048.mask)) ||
               !allowed048(pci))return refused("departure");
        }
        // Scoped property for the x86 25G241 controller CM version getter.
        // No global boot argument and no PCI identity or class changes.
        const uint32_t flags=8;
        publishedFlags=OSData::withBytes(&flags,sizeof(flags));
        if(!publishedFlags)return refused("flags-allocation");
        if((recovering && !allowed048(pci)) || !pci->setProperty("TBTFlags",publishedFlags) ||
           (recovering && !allowed048(pci)) ||
           !pci->setProperty("ASMNativeReady",kOSBooleanTrue)){
            if(pci->getProperty("TBTFlags")==publishedFlags)pci->removeProperty("TBTFlags");
            OSSafeReleaseNULL(publishedFlags);
            return refused("publication");
        }
        setProperty("ASMNativeStage","offered to Apple HAL");
        // Only publish the same NHI service for IOKit matching. Never
        // rescan PCI buses, instantiate private classes, or issue NHI writes.
        if(recovering && !allowed048(pci)){clear048(pci);return refused("stopped");}
        pci->registerService(kIOServiceAsynchronous);
        if(!recovering)armEmpty048(pci);
        return true;
    }
    __attribute__((noinline)) bool prepareAttached048(IOService *owner,const Scope038::Witness048 &attached){
        auto pci=OSDynamicCast(IOPCIDevice,owner);
        const bool alreadyPublished=publishedFlags &&
            pci && pci->getProperty("TBTFlags")==publishedFlags &&
            pci->getProperty("ASMNativeReady")==kOSBooleanTrue;
        Scope038::Scope scope;
        unsigned pass=0,requests=0;
        const char *reason=nullptr;
        auto check=[&](){
            ++pass;
            if(!allowed048(pci) || !profile048()){reason="stopped";return false;}
            if(!scope.checkAttached(pci,attached,7)){reason=scope.rejection();return false;}
            if(!alreadyPublished && !eligible(pci)){reason="board";return false;}
            return true;
        };
        auto refused=[&](const char *fallback){
            const char *why=reason?reason:fallback;
            setProperty("ASM048AttachedFailure",why);
            field048("ASM048Requests",requests);
            IOLog("ASM4242CM attached prep refused pass=%u portmask=%u reason=%s M625=%u\n",
                pass,attached.mask,why,requests);
            return false;
        };
        if(!attached.complete() || !check())return refused("witness");
        setProperty("ASMNativeStage","attached topology checked");
        if(getProperty("ASMNativeHandoff")!=kOSBooleanTrue)return refused("handoff-disabled");
        IORegistryEntry *sb=IORegistryEntry::fromPath(Board049::firmware);
        auto acpi=OSDynamicCast(IOACPIPlatformDevice,sb);
        if(alreadyPublished){
            while(pass<7 && !reason)if(!check())break;
        }
        const bool ready=alreadyPublished ? (!reason && scope.readyAttached(7)) : (acpi && acpi->validateObject(Board049::method)==kIOReturnSuccess &&
            asm_native::handshake([&](uint32_t command,uint32_t &reply){
                OSNumber *cmd=OSNumber::withNumber(command,32);
                OSNumber *timeout=OSNumber::withNumber(1000,32);
                OSObject *args[]={cmd,timeout},*result=nullptr;
                bool send=cmd && timeout && check() && allowed048(pci);
                if(!send && !reason)reason="attached-changed";
                if(send)++requests;
                bool ok=send && acpi->evaluateObject(Board049::method,&result,args,2)==kIOReturnSuccess;
                auto value=OSDynamicCast(OSNumber,result);
                ok=ok && value;
                if(ok)reply=value->unsigned32BitValue();
                OSSafeReleaseNULL(result);OSSafeReleaseNULL(timeout);OSSafeReleaseNULL(cmd);
                return ok;
            },check));
        OSSafeReleaseNULL(sb);
        field048("ASM048Requests",requests);
        if(!ready){setProperty("ASMNativeStage","attached firmware not ready");return refused("firmware");}
        IOSleep(50);
        if((!alreadyPublished && !check()) || !scope.readyAttached(7))return refused("final-check");
        auto ids=scope.ids();
        Scope038::Pair073 original=scope.placeholders(attached);
        Scope038::Witness048 witness{};
        memcpy(&witness,&attached,sizeof(witness));
        if((!getProperty(Scope038::key) && !setProperty(Scope038::key,&ids,sizeof(ids))) ||
           (!getProperty(Scope038::treeKey073) && !setProperty(Scope038::treeKey073,&original,sizeof(original))) ||
           !setProperty("ASM048AttachedWitness",static_cast<void *>(&witness),sizeof(witness)))
            return refused("attached-stamp");
        // The cached port snapshot is no longer needed once its attached
        // witness has been committed. Tell generic reservations to validate
        // that witnessed port as a live tunneled endpoint.
        if(!setProperty("ASM048AttachedMask",uint64_t(attached.mask),32))return refused("attached-mask");
        if(!alreadyPublished){
            const uint32_t flags=8;
            publishedFlags=OSData::withBytes(&flags,sizeof(flags));
            if(!publishedFlags)return refused("flags-allocation");
            if(!allowed048(pci) || !pci->setProperty("TBTFlags",publishedFlags) ||
               !allowed048(pci) || !pci->setProperty("ASMNativeReady",kOSBooleanTrue)){
                if(pci->getProperty("TBTFlags")==publishedFlags)pci->removeProperty("TBTFlags");
                OSSafeReleaseNULL(publishedFlags);
                return refused("publication");
            }
        }
        setProperty("ASMNativeStage","attached offered to Apple HAL");
        if(!allowed048(pci)){clear048(pci);return refused("stopped");}
        pci->registerService(kIOServiceAsynchronous);
        return true;
    }
    // Retire an already-published boot attachment only after the original
    // host path and the departed port have passed seven full, read-only
    // checks. The old witness is removed last, so consumers reject every
    // intermediate property state rather than accepting a partial receipt.
    __attribute__((noinline)) bool recordAttachedDeparture048(IOPCIDevice *pci,
            const Scope038::Witness048 &attached){
        if(!attached.complete() || !allowed048(pci) || !profile048() || pci->isOpen())return false;
        Scope038::Scope scope;
        scope.after048(attached);
        for(unsigned i=0;i<7;++i){
            if(!allowed048(pci) || pci->isOpen() || !scope.check(pci,7))return false;
        }
        if(!scope.ready(7) || !allowed048(pci) || pci->isOpen())return false;
        auto bridges=scope.bridgeIDs();
        unsigned mask=attached.mask;
        if(getProperty("ASM048Bridges") || getProperty("ASM048Departed") ||
           !setProperty("ASM048Bridges",static_cast<void *>(bridges.stub),sizeof(bridges.stub)))return false;
        if(!setProperty("ASM048Departed",static_cast<void *>(&mask),sizeof(mask))){
            removeProperty("ASM048Bridges");return false;
        }
        if(!allowed048(pci) || pci->isOpen()){
            removeProperty("ASM048Departed");removeProperty("ASM048Bridges");return false;
        }
        // ASM048AttachedMask remains a boot diagnostic. Reservation state
        // follows the byte-sized attached witness, which is removed last.
        removeProperty("ASM048AttachedWitness");
        state048("attached-departed");
        field048("ASM048DepartedMask",mask);
        return true;
    }
public:
    bool start(IOService *owner) override {
        return Board049::reviewed && prepare048(owner,false);
    }
    void stop(IOService *owner) override {
        if(!isInactive()){
            field048("ASM048StopSeen",1);
            state048("stopped");
        }
        if(__atomic_exchange_n(&lifecycle048,Stopped048,__ATOMIC_ACQ_REL)!=Working048)
            clear048(owner);
        if(owner && owner->getProperty("ASM048ObserverActive") == kOSBooleanTrue)
            owner->removeProperty("ASM048ObserverActive");
        IOService::stop(owner);
    }
};
OSDefineMetaClassAndStructors(ASM4242NativePrep,IOService)
