#pragma once
#include "PortBudget036.hpp"
#include "Capabilities053.hpp"
// IOService and IODeviceTree metadata only. At initial match the caller and its ancestors
// may legitimately be busy. No power, bus access, waits, or sibling drivers.
// A passing observation says nothing about GPU readiness or physical links.
// Full, idle 18-entry checks in Reservation are still required for activation.
namespace Scope038 {
using Budget036::U;
using Budget036::Word;
using Budget036::Identity;
constexpr char key[]="ASM040PreparedIDs";
using Board049::paths;
using Budget036::firstBridge;
constexpr unsigned slots[]={0,1,2,3,4,5,6,7,8,9,10,11,15,17};
struct Stamp {
    U values[14];
    bool bind(unsigned index,U value){
        if(!value || index>=14 || !Budget036::used(slots[index]) || values[index])return false;
        for(U item:values)if(item==value)return false;
        values[index]=value;
        return true;
    }
    bool same(const Stamp &other)const{
        for(unsigned i=0;i<14;++i)if(Budget036::used(slots[i])!=bool(values[i]) || values[i]!=other.values[i])return false;
        return true;
    }
};
static_assert(sizeof(Stamp)==112 && sizeof(slots)/sizeof(*slots)==14);
#include "Departure048.inc"
#include "Vacancy070.inc"
#include "Residue073.inc"
class Scope final {
    class Chain {
        IOService *entries[11];
        unsigned n=0;
    public:
        explicit Chain(IOService *s){if(s){s->retain();entries[n++]=s;}}
        Chain(const Chain &)=delete;
        Chain &operator=(const Chain &)=delete;
        ~Chain(){while(n)entries[--n]->release();}
        IOService *up(){
            if(!n || n==11)return nullptr;
            auto last=entries[n-1];
            if(last->isInactive())return nullptr;
            IORegistryEntry *parent=last->copyParentEntry(gIOServicePlane);
            auto s=OSDynamicCast(IOService,parent);
            if(!s || s!=last->getProvider() || s->isInactive() || last->isInactive()){
                OSSafeReleaseNULL(parent);
                return nullptr;
            }
            entries[n++]=s;
            return s;
        }
        bool valid()const{
            if(n!=11-2*firstBridge)return false;
            for(unsigned i=0;i<n;++i)if(entries[i]->isInactive() ||
                (i && entries[i-1]->getProvider()!=entries[i]))return false;
            return true;
        }
    };
    static bool text(IOService *p,const char *k,const char *s){
        OSObject *o=p->copyProperty(k);
        auto t=OSDynamicCast(OSString,o);
        bool ok=t && t->isEqualTo(s);
        OSSafeReleaseNULL(o);
        return ok;
    }
    static bool bytes(IOService *p,const char *k,const void *x,unsigned len){
        OSObject *o=p->copyProperty(k);
        auto d=OSDynamicCast(OSData,o);
        bool ok=d && d->getLength()==len && d->isEqualTo(x,len);
        OSSafeReleaseNULL(o);
        return ok;
    }
    static bool hardware(IOPCIDevice *p,unsigned idx,Word card,Word code){
        Word vendor=card&0xffff,model=card>>16;
        return p && !p->isInactive() && idx<9 && text(p,"acpi-path",paths[idx]) &&
            bytes(p,"vendor-id",&vendor,4) && bytes(p,"device-id",&model,4) &&
            bytes(p,"class-code",&code,4) && p->getProperty("IOPCIResourced")==kOSBooleanTrue &&
            !p->getProperty("PCI-Thunderbolt") && !p->getProperty("IOPCITunnelID") &&
            !p->getProperty("IOPCITunnelled") && !p->getProperty("IOPCIHotPlug") &&
            !p->getProperty("IOPCILinkChange") && check053(p,idx==8?9:idx,false);
    }
    __attribute__((noinline)) static bool bridge(IOPCIDevice *p,unsigned i,Stamp &s,unsigned online=0,Vacancy070 *cold=nullptr){
        if(i>=8 || !p || !s.bind(i,p->getRegistryEntryID()))return false;
        const auto &spec=Budget036::path[i];
        if(!hardware(p,i,spec.pci,0x060400) || p->getDeviceNumber()!=spec.dev ||
           p->getFunctionNumber()!=spec.fn || p->getProperty("IOPCIConfigured")!=kOSBooleanTrue ||
           p->getProperty("assigned-addresses") || !text(p,"pcidebug",spec.bdf) ||
           !bytes(p,"ranges",spec.ranges,sizeof(spec.ranges)))return false;
        OSObject *role=p->copyProperty("IOPCIHPType");
        auto num=OSDynamicCast(OSNumber,role);
        const bool hp=spec.hp?(num && num->unsigned64BitValue()==spec.hp):!role;
        OSSafeReleaseNULL(role);
        if(!hp || p->isInactive())return false;
        const uint8_t expected=1;
        if(i==3 ? !bytes(p,Budget036::tag,&expected,1) : p->getProperty(Budget036::tag)!=nullptr)return false;
        if(i==4 || i==5){
            if(p->getProperty("IOPCITunnelLinkChange")!=kOSBooleanTrue)return false;
            if(p->getProperty("IOPCIOnline")!=((online&(1u<<(i-4)))?kOSBooleanTrue:nullptr)){
                if(cold)cold->refuse(i-4,"online-property");
                return false;
            }
            if(p->getProperty("IOPCITunnelBootDefer")){
                if(cold)cold->refuse(i-4,"boot-defer");
                return false;
            }
            return true;
        }
        return !p->getProperty("IOPCITunnelLinkChange");
    }
    static bool bus(IOService *p,unsigned index,Stamp &s){
        return p && !p->isInactive() && !strcmp(p->getMetaClass()->getClassName(),"IOPCI2PCIBridge") &&
               s.bind(index,p->getRegistryEntryID());
    }
    __attribute__((noinline)) static bool ports(IOService *owner,IOPCIDevice *down,Stamp &s,Vacancy070 *cold,unsigned online){
        if(!owner || !down)return false;
        OSIterator *it=owner->getChildIterator(gIOServicePlane);
        if(!it)return false;
        unsigned mask=0;
        bool ok=true;
        while(auto o=it->getNextObject()){
            auto x=OSDynamicCast(IOPCIDevice,o);
            if(!x || x->isInactive() || x->getProvider()!=owner){ok=false;break;}
            unsigned j=x->getDeviceNumber();
            if(j>3 || (mask&(1U<<j)) || ((j==3)!=(x==down)) || !bridge(x,j+4,s,online,cold) ||
               x->getProvider()!=owner || x->isInactive()){ok=false;break;}
            // Each child is borrowed only for its current iterator step.
            if(cold && j<2 && (!cold->observe(x,j) || !cold->observe(x,j) ||
                x->getProvider()!=owner || x->isInactive())){ok=false;break;}
            mask|=1U<<j;
        }
        ok=ok && mask==15 && it->isValid() && !owner->isInactive();
        it->release();
        return ok;
    }
    __attribute__((noinline)) static bool measure(IOPCIDevice *p,Stamp &s,Vacancy070 *cold=nullptr,unsigned online=0,bool witness=false){
        if(online>(witness?3u:2u) || (cold && online))return false;
        if(!hardware(p,8,0x24251b21,0x0c0340) || p->getDeviceNumber() || p->getFunctionNumber() ||
           p->getProperty("ranges") || p->getProperty("IOPCIHPType") || p->getProperty(Budget036::tag) ||
           p->getProperty("IOPCITunnelLinkChange") || !text(p,"pcidebug",Board049::endpoints[1]) ||
           !bytes(p,"assigned-addresses",Budget036::nhiBars,sizeof(Budget036::nhiBars)) ||
           !s.bind(13,p->getRegistryEntryID()))return false;
        Chain chain(p);
        if(!bus(chain.up(),12,s))return false;
        auto down=OSDynamicCast(IOPCIDevice,chain.up());
        for(unsigned n=4;n>firstBridge;--n){
            auto iopp=chain.up();
            if(!bus(iopp,7+n,s) || (n==4 && !ports(iopp,down,s,cold,online)))return false;
            if(!bridge(OSDynamicCast(IOPCIDevice,chain.up()),n-1,s))return false;
        }
        return chain.valid();
    }
    Stamp pinned{};
    Vacancy070 vacancy{};
    unsigned passes=0;
    bool failed=false;
public:
#include "Witness048.inc"
    // The USB interrupt probe can run before the NHI. Use its own provider
    // chain and the reviewed BAR, without waiting on the other functions.
    __attribute__((noinline)) static bool usb049(IOPCIDevice *p){
        if(!Board049::reviewed || !p || p->isInactive() || p->isOpen() ||
           p->getDeviceNumber() || p->getFunctionNumber() || p->getProperty("IOPCITunnelID") ||
           p->getProperty("IOPCITunnelled") || !text(p,"pcidebug",Board049::endpoints[0]) ||
           !bytes(p,"assigned-addresses",Budget036::usbBar,sizeof(Budget036::usbBar)))return false;
        Chain chain(p);
        Stamp s{};
        if(!s.bind(13,p->getRegistryEntryID()) || !bus(chain.up(),12,s) ||
           !bridge(OSDynamicCast(IOPCIDevice,chain.up()),6,s))return false;
        for(unsigned n=4;n>firstBridge;--n){
            if(!bus(chain.up(),7+n,s) || !bridge(OSDynamicCast(IOPCIDevice,chain.up()),n-1,s))return false;
        }
        return chain.valid() && !p->isOpen();
    }
    // Once a match changes, do not issue another firmware request on the
    // strength of a subsequent, coincidentally good observation.
    __attribute__((noinline)) bool check(IOPCIDevice *p,unsigned limit=5){
        if(failed || limit<5 || limit>7 || passes>=limit){failed=true;return false;}
        if(vacancy.departed){
            // Resolve all pinned ancestors before even reading a bridge register.
            Stamp before{};
            if(!p || p->isOpen() || p->getBusyState() || !measure(p,before) ||
               !pinned.same(before)){failed=true;return false;}
        }
        Stamp sample{};
        if(!measure(p,sample,&vacancy)){failed=true;return false;}
        if(!vacancy.distinct(sample)){vacancy.failure="identity";failed=true;return false;}
        if((passes || vacancy.departed) && !pinned.same(sample)){vacancy.failure="host-changed";failed=true;return false;}
        if(!passes)pinned=sample;
        ++passes;
        return true;
    }
    // Boot with an already negotiated PCIe tunnel. Accept only the exact
    // two-plane witness captured twice before any firmware command.
    __attribute__((noinline)) bool checkAttached(IOPCIDevice *p,const Witness048 &expected,unsigned limit=5){
        if(failed || !expected.complete() || limit<5 || limit>7 || passes>=limit){failed=true;return false;}
        Witness048 sample{};
        if(!capture048(p,expected.mask,sample) || !expected.same(sample)){
            vacancy.failure="attached-changed";failed=true;return false;
        }
        if((passes || vacancy.departed) && !pinned.same(sample.host)){
            vacancy.failure="host-changed";failed=true;return false;
        }
        if(!passes)pinned=sample.host;
        ++passes;
        return true;
    }
    // Later reconnect may have lost the original DT placeholder. Skip the cold-only check.
    __attribute__((noinline)) static bool unchanged061(IOPCIDevice *p,const Identity &id,unsigned online=0,
            const Witness048 *attached=nullptr,unsigned retired=0){
        if(online>2 || (retired & ~(attached?attached->mask:0U)))return false;
        unsigned mask=online?(1u<<(online-1)):0;
        if(attached && attached->mask){
            const unsigned active=attached->mask & ~retired;
            if(!attached->complete() || (mask&active))return false;
            mask|=active;
        }
        Stamp next{};
        if(!id.complete() || !measure(p,next,nullptr,mask,true))return false;
        for(unsigned i=0;i<14;++i)if(next.values[i]!=id.id[slots[i]])return false;
        return true;
    }
    bool ready(unsigned limit=5)const{return !failed && (limit==5 || limit==7) && passes==limit;}
    bool readyAttached(unsigned limit=5)const{return !failed && (limit==5 || limit==7) && passes==limit;}
    const Live048 &last048()const{return vacancy.last;}
    Pair073 bridgeIDs()const{return {{vacancy.ids[2],vacancy.ids[3]}};}
    unsigned rejectedPort()const{return vacancy.port;}
    const char *rejection()const{return vacancy.failure?vacancy.failure:"topology";}
    const Stamp &ids()const{return pinned;}
    Pair073 placeholders()const{return {{vacancy.ids[0],vacancy.ids[1]}};}
    Pair073 placeholders(const Witness048 &w)const{return {{w.children[0],w.children[1]}};}
    __attribute__((noinline)) static bool attachedWitness(IOPCIDevice *pci,Witness048 &out){
        if(!pci || pci->isInactive())return false;
        OSIterator *it=pci->getChildIterator(gIOServicePlane);
        if(!it)return false;
        bool found=false,ok=true;
        unsigned total=0;
        while(auto item=it->getNextObject()){
            if(++total>8){ok=false;break;}
            auto client=OSDynamicCast(IOService,item);
            if(!client || strcmp(client->getMetaClass()->getClassName(),"ASM4242NativePrep"))continue;
            if(found || client->isInactive() || client->getProvider()!=pci){ok=false;break;}
            found=true;
            if(client->getProperty("ASM048AttachedWitness")){
                OSObject *raw=client->copyProperty("ASM048AttachedWitness");
                auto data=OSDynamicCast(OSData,raw);
                auto bytes=data && data->getLength()==sizeof(out)?data->getBytesNoCopy():nullptr;
                if(bytes)copyWitness048(out,bytes);
                OSSafeReleaseNULL(raw);
                if(!bytes || !out.complete())ok=false;
            }
            if(client->isInactive() || client->getProvider()!=pci){ok=false;break;}
        }
        ok=ok && found && it->isValid() && !pci->isInactive();
        it->release();
        return ok;
    }
    __attribute__((noinline)) static bool matched(IOPCIDevice *pci,const Identity &id,Pair073 &original,
            unsigned *departed=nullptr,Witness048 *attached=nullptr){
        if(!pci || pci->isInactive() || !id.complete())return false;
        Stamp expected{};
        for(unsigned k=0;k<14;++k)if(Budget036::used(slots[k]) && !expected.bind(k,id.id[slots[k]]))return false;
        OSIterator *it=pci->getChildIterator(gIOServicePlane);
        if(!it)return false;
        bool ok=true,found=false;
        unsigned total=0,mask=0;
        Witness048 witness{};
        while(auto o=it->getNextObject()){
            if(++total>8){ok=false;break;}
            auto client=OSDynamicCast(IOService,o);
            if(!client || strcmp(client->getMetaClass()->getClassName(),"ASM4242NativePrep"))continue;
            if(found || client->isInactive() || client->getProvider()!=pci ||
               !bytes(client,key,&expected,sizeof(expected)) || !original.load(client,id) ||
               client->getProvider()!=pci || client->isInactive()){ok=false;break;}
            if(client->getProperty("ASM048Departed")){
                OSObject *raw=client->copyProperty("ASM048Departed");
                auto d=OSDynamicCast(OSData,raw);
                auto ptr=d && d->getLength()==sizeof(mask)?d->getBytesNoCopy():nullptr;
                if(ptr)memcpy(&mask,ptr,sizeof(mask));
                OSSafeReleaseNULL(raw);
                // The two external IOPPs are outside the 14 early host IDs.
                // An observed departure binds both from capture to replug.
                if(!mask || mask>3 || !departed ||
                   !bytes(client,"ASM048Bridges",id.id+12,2*sizeof(U)) ||
                   !bytes(client,"ASM048Departed",&mask,sizeof(mask))){ok=false;break;}
            }else if(client->getProperty("ASM048Bridges")){ok=false;break;}
            if(client->getProperty("ASM048AttachedWitness")){
                OSObject *rawWitness=client->copyProperty("ASM048AttachedWitness");
                auto data=OSDynamicCast(OSData,rawWitness);
                auto bytes=data && data->getLength()==sizeof(witness)?data->getBytesNoCopy():nullptr;
                if(bytes)copyWitness048(witness,bytes);
                OSSafeReleaseNULL(rawWitness);
                Pair073 pair{{witness.children[0],witness.children[1]}};
                if(!bytes || mask || !witness.complete() || !pair.same(original) ||
                   witness.bridges[0]!=id.id[12] || witness.bridges[1]!=id.id[13])ok=false;
                for(unsigned k=0;ok && k<14;++k)if(witness.host.values[k]!=id.id[slots[k]])ok=false;
            }else if(attached){
                memset(&witness,0,sizeof(witness));
            }
            if(client->isInactive() || client->getProvider()!=pci){ok=false;break;}
            found=true;
        }
        ok=ok && found && it->isValid() && !pci->isInactive();
        it->release();
        if(ok && departed)*departed=mask;
        if(ok && attached)*attached=witness;
        return ok;
    }
};
} // namespace Scope038
