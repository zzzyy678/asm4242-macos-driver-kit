// Bounded, read-only registry walks on this board. Previously occupied
// boot ports also need a live PCI vacancy check. No writes or requests.
// Invoked on explicit gated selection and once more from a matching probe.
namespace PeerScope061 {
using namespace PeerOffer060;
using IO=IOService;
constexpr U invalid=~U(0);
constexpr unsigned downType=0x100101,upType=0x100102;
#define ASM061_PREFIX "IOService:/AppleACPIPlatformExpert/PCI0@0/AppleACPIPCI/GPP7@2,1/IOPP/UP00@0/IOPP/DP00@0/IOPP/U4UP@0/IOPP/"
#define ASM061_ROUTER ASM061_PREFIX "U4P3@3/IOPP/UHI0@0/ASM4242PollHAL/AppleThunderboltNHI/IOThunderboltController/IOThunderboltPort@5/IOThunderboltSwitchUSB4/IOThunderboltPort@"
constexpr const char *forward061[]={ASM061_PREFIX "U4P0@0",ASM061_PREFIX "U4P1@1"};
constexpr const char *reverse061[]={ASM061_ROUTER "6",ASM061_ROUTER "7"};
#undef ASM061_ROUTER
#undef ASM061_PREFIX
static bool named(IO *n,const char *cls){
    return n && !n->isInactive() && !strcmp(n->getMetaClass()->getClassName(),cls);
}
static U value(IO *n,const char *key){
    if(!n || n->isInactive())return invalid;
    OSObject *x=n->copyProperty(key);
    auto b=OSDynamicCast(OSNumber,x);
    const auto u=b?b->unsigned64BitValue():invalid;
    OSSafeReleaseNULL(x);
    return u;
}
static bool connection(IO *n,IO *p){
    return n && p && !n->isInactive() && !p->isInactive() && n->getProvider()==p;
}
static bool absent(IO *n){
    return n && !n->getProperty("PCI Entry ID") && !n->getProperty("PCI Path") &&
        !n->getProperty("Tunnel Endpoint GUID") && !n->getProperty("Tunnel Endpoint Device Vendor ID") &&
        !n->getProperty("Tunnel Endpoint Device Model ID") && !n->getProperty("Terminate Reason");
}
class List {
    IO *parent;
    OSIterator *it;
    bool valid=true;
public:
    explicit List(IO *s):parent(s),it(s&&!s->isInactive()?s->getChildIterator(gIOServicePlane):nullptr){}
    ~List(){OSSafeReleaseNULL(it);}
    List(const List &)=delete;
    List &operator=(const List &)=delete;
    IO *next(){
        if(!it || !valid)return nullptr;
        auto o=it->getNextObject();
        if(!o)return nullptr;
        auto q=OSDynamicCast(IOService,o);
        valid=connection(q,parent);
        return valid?q:nullptr;
    }
    bool end(){
        return it && valid && !it->getNextObject() && it->isValid() && !parent->isInactive();
    }
    static bool emptyOrOnly(IO *n,IO *expected){
        List list(n);
        return (!expected || list.next()==expected) && list.end() && (!expected || connection(expected,n));
    }
};
class Parents {
    IO *nodes[11]{};
    unsigned size=0;
public:
    explicit Parents(IO *n){if(n){n->retain();nodes[size++]=n;}}
    Parents(const Parents &)=delete;
    Parents &operator=(const Parents &)=delete;
    ~Parents(){while(size){--size;OSSafeReleaseNULL(nodes[size]);}}
    IO *next(){
        if(!size || size>=11)return nullptr;
        IO *prev=nodes[size-1];
        if(prev->isInactive())return nullptr;
        IORegistryEntry *o=prev->copyParentEntry(gIOServicePlane);
        auto n=OSDynamicCast(IOService,o);
        if(!connection(prev,n)){OSSafeReleaseNULL(o);return nullptr;}
        nodes[size++]=n;return n;
    }
    bool valid()const{
        for(unsigned i=1;i<size;++i)if(!connection(nodes[i-1],nodes[i]))return false;
        return size>1;
    }
};
struct Remote {
    IO *port=nullptr,*router=nullptr,*wrapper=nullptr,*lane=nullptr,*root=nullptr,*five=nullptr;
    IO *first()const{return wrapper?wrapper:router;}
    __attribute__((noinline)) Why observe(unsigned slot,Peer &out,bool online=false)const{
        if(!named(port,"IOThunderboltPort") || !named(router,"IOThunderboltSwitchUSB4") ||
           !connection(port,router) || !connection(first(),lane) ||
           !connection(lane,root) || !connection(root,five))return InvalidChain;
        const U upstream=value(router,"Upstream Port Number"),adapter=value(port,"Port Number");
        if(upstream<1 || upstream>63 || adapter<1 || adapter>63 || upstream==adapter)return WrongPort;
        if(wrapper && (!connection(router,wrapper) || !named(wrapper,"IOThunderboltPort") || !wrapper->getRegistryEntryID() ||
           value(wrapper,"Port Number")!=upstream || value(wrapper,"Adapter Type")!=1 ||
           !List::emptyOrOnly(wrapper,router)))return InvalidChain;
        const U uid=value(router,"UID"),route=value(router,"Route String");
        const U device=value(router,"Device ID"),vendor=value(router,"Vendor ID");
        if(!Identity085::peerUID(uid))return DifferentBox;
        if(value(port,"Adapter Type")!=upType || !Identity085::routerID(vendor) ||
           !Identity085::routerID(device) || value(port,"Vendor ID")!=vendor ||
           value(port,"Device ID")!=device || value(router,"Depth")!=1)return WrongModel;
        const U limit=router->getProperty("Max Port Number")?value(router,"Max Port Number"):63;
        if(limit>63 || limit<adapter || limit<upstream)return InvalidChain;
        if((!online && !absent(port)) || router->getProperty("Terminate Reason"))return StaleAssociation;
        List list(router);U mask=0;
        while(auto child=list.next()){
            const U n=value(child,"Port Number");
            if(n<1 || n>limit || mask&(U(1)<<n) || !named(child,"IOThunderboltPort") ||
               value(child,"Vendor ID")!=vendor || value(child,"Device ID")!=device)return InvalidChain;
            mask|=U(1)<<n;
            if(n==adapter){
                if(child!=port)return InvalidChain;
            }else{
                const U type=value(child,"Adapter Type");
                if(type==invalid || type==downType || type==upType || !List::emptyOrOnly(child,nullptr))
                    return ForeignActivity;
            }
            if(!connection(child,router))return LateChange;
        }
        if(!(mask&(U(1)<<adapter)) || !list.end())return InvalidChain;
        const unsigned present=(router->getProperty("Device Vendor ID")?1:0) |
                (router->getProperty("Device Model ID")?2:0) |
                (router->getProperty("Device Model Revision")?4:0);
        const U model=Identity085::peerModel(device,present,value(router,"Device Vendor ID"),
                value(router,"Device Model ID"),value(router,"Device Model Revision"));
        if(!model)return WrongModel;
        if(value(lane,"Port Number")!=2*slot-1)return WrongPort;
        out={port->getRegistryEntryID(),router->getRegistryEntryID(),wrapper?wrapper->getRegistryEntryID():0,
             uid,route,model,vendor|(upstream<<16)|(adapter<<24)};
        return OK;
    }
};
static bool portType(IO *n,unsigned type){
    return named(n,"IOThunderboltPort") && value(n,"Adapter Type")==type &&
           value(n,"Vendor ID")==0x174c && value(n,"Device ID")==0x2428;
}
static bool nativeFlags(IO *uhi){
    OSObject *raw=uhi->copyProperty("TBTFlags");
    auto data=OSDynamicCast(OSData,raw);
    const uint32_t expected=8;
    const bool ok=data && data->getLength()==sizeof(expected) && data->isEqualTo(&expected,sizeof(expected));
    OSSafeReleaseNULL(raw);
    return ok;
}
static bool down(IO *port,unsigned n,Host &h,const HostChoice056::View &main,const HostChoice056::View *other){
    const bool selected=n==h.slot+5;
    const bool native=selected || other;
    const auto &v=selected || !other?main:*other;
    if(!portType(port,downType) || value(port,"PCI Device")!=n-6 || value(port,"PCI Function") ||
       port->getProperty("Terminate Reason"))return false;
    const auto id=port->getRegistryEntryID();
    List clients(port);
    auto owner=clients.next();
    if(!named(owner,native?"AppleThunderboltPCIDownAdapter":"ASM4242PCIHold") ||
       value(owner,"Adapter Type")!=downType || value(owner,"IOProbeScore")!=(native?4096:16384) ||
       !Poll029::textIs(owner,"CFBundleIdentifier",native?"com.apple.driver.AppleThunderboltPCIDownAdapter":"dev.zzzyy678.ASM4242CM") ||
       !List::emptyOrOnly(owner,nullptr))return false;
    if(native){
        if(v.slot!=n-5 || v.word!=(HostChoice056::Taken|id) || value(port,"PCI Entry ID")!=v.pci ||
           !Poll029::textIs(port,"PCI Path",forward061[n-6]) || owner->getProperty("ASMPCIHoldActive"))return false;
    }else if(value(owner,"ASMPCIHoldActive")!=downType || !absent(port))return false;
    h.id[selected?Down:OtherDown]=id;
    h.id[selected?Apple:Protected]=owner->getRegistryEntryID();
    return connection(owner,port) && clients.end();
}
#include "Network046.inc"
#include "Storage047.inc"
#include "QuietPort065.inc"
#include "BootPeer048.inc"
__attribute__((noinline)) static Why ports(IO *parent,Host &h,const HostChoice056::View &v,const Remote *r,const HostChoice056::View *other,Poll029::Bridge046 *net,const Poll029::Reservation &reservation){
    if(!portType(parent,2) || value(parent,"Port Number")!=5 || (r&&parent!=r->five))return InvalidChain;
    h.id[Upstream]=parent->getRegistryEntryID();
    List roots(parent);
    auto router=roots.next();
    if(!named(router,"IOThunderboltSwitchUSB4") || (r&&router!=r->root))return InvalidChain;
    h.rootUID=value(router,"UID");
    if(!Identity085::hostUID(h.rootUID) ||
       value(router,"Route String") || value(router,"Depth") ||
       value(router,"Vendor ID")!=0x174c || value(router,"Device ID")!=0x2428 ||
       value(router,"Upstream Port Number")!=5 || value(router,"Max Port Number")!=11)return InvalidChain;
    h.id[Root]=router->getRegistryEntryID();
    List list(router);unsigned mask=0;
    while(auto p=list.next()){
        U n=value(p,"Port Number");
        if(n<1 || n==5 || n>11 || (mask&(1U<<n)))return InvalidChain;
        mask|=1U<<n;
        if(n<=4){
            const bool active=n==2*h.slot-1;
            if(!portType(p,1) || value(p,"Lane")!=(n%2?1:2) || value(p,"Dual-Link Port")!=(n%2?n+1:n-1) ||
               !Poll029::textIs(p,"Socket ID",n<3?"1":"2"))return WrongPort;
            if(active){
                if(r && p!=r->lane)return WrongPort;
                h.id[Lane]=p->getRegistryEntryID();
            }
            const unsigned index=unsigned((n-1)/2);
            const unsigned activeBoot=reservation.attachedMask() & ~(net?net->retired048:0U);
            if((n&1) && (activeBoot&(1u<<index))){
                const auto *peer=reservation.peerAtBoot(index);
                if(!peer || !other || (r && active) || (net && peer->uid==net->incoming) || peer->uid==h.rootUID)return ForeignActivity;
                Poll029::Bridge046 boot{};
                boot.side=index+1;boot.prior=*peer;boot.expectedLane=p->getRegistryEntryID();
                Scope038::Witness048 record{};
                if(!reservation.attachedSnapshot(record) || !sibling047(p,router,parent,boot) ||
                   !boot.apple || boot.pci!=record.children[index] || boot.link)return ForeignActivity;
            }else if(net && other && r && n==2*(3-h.slot)-1){
                if(!sibling047(p,router,parent,*net))return ForeignActivity;
            }else if(!List::emptyOrOnly(p,(r && active)?r->first():nullptr))return ForeignActivity;
        }else if(n<=7){
            if(!down(p,unsigned(n),h,v,other))return NoOwner;
        }else if(!portType(p,n<=9?0x200101:0xe0101))return InvalidChain;
        if(!connection(p,router))return LateChange;
    }
    if(mask!=0xfde || !list.end() || !connection(router,parent) || !roots.end())return LateChange;
    return OK;
}
static bool vacant048(IOPCIDevice *pci,unsigned side,unsigned departed,Scope038::Live048 *out=nullptr){
    return (departed&(1u<<side))?Scope038::empty048(pci,side,false,out,nullptr,true):quietPort065(pci);
}
__attribute__((noinline)) static Why external(IOPCIDevice *p,const Poll029::Reservation &reservation,Host &h,
        const Scope038::Pair073 &original,bool reconnect,bool dual,unsigned used,Poll029::Bridge046 *net){
    const unsigned online=(net && net->pci)?net->side:0;
    if(online>2)return ResourceChange;
    const unsigned retired=net?net->retired048:0U;
    const unsigned departed=reservation.departed048()|retired;
    Scope038::Witness048 attached{};
    const unsigned bootMask=reservation.attachedMask();
    const unsigned attachedMask=bootMask & ~retired;
    if((retired & ~bootMask) || (online && (attachedMask&(1u<<(online-1)))))return ResourceChange;
    if(bootMask && (!reservation.attachedSnapshot(attached) || attached.mask!=bootMask))return ResourceChange;
    const unsigned absentOK=departed|attachedMask|(dual?used:(reconnect?1u<<(h.slot-1):0));
    Scope038::Tree073 tree{};
    Parents parents(p);
    auto pp=parents.next();auto internal=parents.next();auto owner=parents.next();
    if(!owner || !named(pp,"IOPCI2PCIBridge") || !named(internal,"IOPCIDevice") ||
       !named(owner,"IOPCI2PCIBridge") || pp->getRegistryEntryID()!=reservation.identity(15) ||
       internal->getRegistryEntryID()!=reservation.identity(7) || owner->getRegistryEntryID()!=reservation.identity(11))
        return ResourceChange;
    List children(owner);unsigned seen=0;
    while(auto device=children.next()){
        auto pci=OSDynamicCast(IOPCIDevice,device);
        if(!pci)return ResourceChange;
        const auto n=pci->getDeviceNumber();
        if(n>3 || (seen&(1U<<n)) || pci->getFunctionNumber() ||
           pci->getRegistryEntryID()!=reservation.identity(4+n))return ResourceChange;
        seen|=1U<<n;
        if(n>=2)continue;
        const bool selected=n+1==h.slot;
        List bridges(pci);auto link=bridges.next();
        if(!named(link,"IOPCI2PCIBridge") || link->getRegistryEntryID()!=reservation.identity(12+n) ||
           link->getPowerState()!=2 || pci->getPowerState()!=2 || link->getBusyState() || pci->getBusyState() ||
           !Scope038::check053(pci,4+n,true) || !connection(link,pci))return ResourceChange;
        if(selected || dual){
            if(value(pci,"Thunderbolt Entry ID")!=h.id[selected?Down:OtherDown] ||
               !Poll029::textIs(pci,"Thunderbolt Path",reverse061[n]))return StaleAssociation;
        }else if(pci->getProperty("Thunderbolt Entry ID") || pci->getProperty("Thunderbolt Path"))return StaleAssociation;
        if(online==n+1){
            if(!dual || selected || !(used&(1u<<n)) || !onlinePCI047(pci,link,*net) ||
               !tree.attached047(pci,n,net->pci))return ResourceChange;
        }else if(attachedMask&(1u<<n)){
            const auto *peer=reservation.peerAtBoot(n);
            Poll029::Bridge046 boot{};
            if(!peer)return ResourceChange;
            boot.prior=*peer;boot.pci=attached.children[n];
            // An existing path may be the selected socket during the dual
            // baseline. Never approve a new offer over a live boot path.
            if(!dual || (selected && net) || !attached.complete() ||
               !bootChild048(pci,n,attached,tree) || !onlinePCI047(pci,link,boot))return ResourceChange;
        }else if(!List::emptyOrOnly(link,nullptr) ||
            !((departed&(1u<<n))?tree.gone048(pci,n,reservation.identity(3)):
                                 tree.read(pci,n,absentOK&(1u<<n))) ||
            !absent(pci) || !connection(link,pci) || !vacant048(pci,n,departed,
                selected && net?&net->selected:nullptr))return ResourceChange;
        h.id[selected?PCI:OtherPCI]=pci->getRegistryEntryID();
        h.id[selected?Bus:OtherBus]=link->getRegistryEntryID();
        if(!bridges.end() || !connection(pci,owner))return LateChange;
    }
    h.vanished073=tree.vanished(unsigned(h.slot));
    return seen==15 && children.end() && parents.valid() &&
        (dual || departed || attachedMask?tree.later078(original,reservation.identity(3),absentOK,online,online?net->pci:0,
              bootMask?&attached:nullptr,retired):
            tree.later(original,reservation.identity(3),reconnect?unsigned(h.slot):0))?OK:LateChange;
}
__attribute__((noinline)) static Why snapshot(IO *ctl,IO *c,IO *n,ASM4242PollHAL *hal,IOPCIDevice *uhi,
        const Poll029::Reservation &reservation,HostChoice056::View v,const Remote *r,Host &h,bool reconnect,const HostChoice056::View *other=nullptr,unsigned used=0,Poll029::Bridge046 *net=nullptr){
    if(net && (!other || !r || reconnect || ctl))return InvalidChain;
    if(!uhi || !hal || (reservation.attachedMask() && !uhi->isOpen(hal)) || (v.slot!=1 && v.slot!=2) || !(v.word&HostChoice056::Taken) || v.word&HostChoice056::Closed ||
       !connection(c,n) || !connection(n,hal) || !connection(hal,uhi) ||
       !Poll029::exact(c,"IOThunderboltController",0x198) ||
       !Poll029::exact(n,"AppleThunderboltNHI",Poll029::Q::nhiSize) ||
       !Poll029::exact(hal,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) ||
       !Poll029::textIs(hal,"ASMPCIProfile","hold-035") ||
       !Poll029::textIs(hal,"Hardware Owner","AppleThunderboltNHI") ||
       !Poll029::textIs(hal,"CFBundleIdentifier","dev.zzzyy678.ASM4242CM") ||
       uhi->getProperty("ASMNativeReady")!=kOSBooleanTrue || uhi->getProperty("Stage2_CM_Mode") || !nativeFlags(uhi) ||
       uhi->getRegistryEntryID()!=reservation.identity(17))return InvalidChain;
    h.slot=v.slot;
    h.id[Manager]=c->getRegistryEntryID();h.id[NHI]=n->getRegistryEntryID();
    h.id[HAL]=hal->getRegistryEntryID();h.id[UHI]=uhi->getRegistryEntryID();
    List list(c);unsigned seen=0;
    while(auto x=list.next()){
        unsigned role=0;
        if(named(x,"IOThunderboltPort")){
            role=1;
            if(seen&role)return InvalidChain;
            auto reason=ports(x,h,v,r,other,net,reservation);
            if(reason!=OK)return reason;
        }else if(named(x,"ASM4242PollControl")){
            if(ctl && ctl!=x)return HostChanged;
            role=2;h.id[Control]=x->getRegistryEntryID();
        }else if(named(x,"IOThunderboltLocalNode"))role=4;
        else return ForeignActivity;
        if((role&seen) || !connection(x,c))return LateChange;
        seen|=role;
    }
    if(net && net->link && !local046(c,*net))return ForeignActivity;
    Scope038::Pair073 original{};
    if(seen!=7 || !list.end())return ResourceChange;
    if(!reservation.still061(uhi,!other && r==nullptr,original,net && net->pci?net->side:0,
          net?net->retired048:0))return HostChanged;
    // A boot departure can remove a DT entry before the first match. Its
    // receipt never establishes an offer, a peer or an online association.
    const auto why=external(uhi,reservation,h,original,reconnect,other!=nullptr,used,net);
    if(why!=OK)return why;
    if(!h.valid() || v.pci!=h.id[PCI] || v.bridge!=h.id[Bus])return HostChanged;
    // Only the protected sibling has started. No permission follows an
    // earlier upstream start, an incomplete journal, or a second attempt.
    const auto &log=PortTrace037::log;
    if(other){
        if(other->pci!=h.id[OtherPCI] || other->bridge!=h.id[OtherBus])return HostChanged;
        return connection(c,n) && connection(n,hal) && connection(hal,uhi) &&
               !log.count() && !log.corrupt() && !log.lost()?OK:ForeignActivity;
    }
    if(log.count()!=1 || log.corrupt() || log.lost() || log.prefix(1)!=1)return ForeignActivity;
    const U *row=log.rows[0].value;
    if((row[PortTrace037::Header]&255)!=PortTrace037::Start || row[PortTrace037::Type]!=downType ||
       row[PortTrace037::Client]!=h.id[Protected] || row[PortTrace037::Provider]!=h.id[OtherDown] ||
       row[PortTrace037::Host]!=h.id[Root] || row[PortTrace037::Controller]!=h.id[Manager] ||
       row[PortTrace037::Port]!=8-h.slot || row[PortTrace037::Flags]!=103)return ForeignActivity;
    return connection(c,n) && connection(n,hal) && connection(hal,uhi) && log.count()==1?OK:LateChange;
}
// A registry walk does not freeze other publishers. Compare two
// independent observations in the same order. The second read of the
// peer must precede the second host check so a changed PCI window or an
// existing client appearing during the identity read can be rejected.
// Never loop, block for a new device, or hold an IOLock across a walk.
__attribute__((noinline)) static bool confirm(IO *c,IO *n,ASM4242PollHAL *hal,IOPCIDevice *uhi,
        const Poll029::Reservation &reservation,HostChoice056::View v,const Remote &r,const Host &h,const Peer &peer,bool reconnect,const HostChoice056::View *sibling=nullptr,unsigned used=0,const Poll029::Bridge046 *net=nullptr){
    Poll029::Bridge046 again{};
    if(net)again.inherit(*net);
    Host next{};Peer other{};
    if(r.observe(unsigned(v.slot),other)!=OK || peer.port!=other.port || peer.router!=other.router ||
       peer.wrapper!=other.wrapper || !peer.sameDevice(other) || peer.route!=other.route)return false;
    return snapshot(nullptr,c,n,hal,uhi,reservation,v,&r,next,reconnect,sibling,used,net?&again:nullptr)==OK &&
           next.same(h) && (!net || net->same(again));
}
} // namespace PeerScope061
