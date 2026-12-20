// Mac Pro 25G241 x86_64. Delayed dual activation after verified cold start.
// Apple owns all DMA, command completion, routing and IP service decisions.
#include "NativePrep039.cpp"
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOCommandGate.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOLocks.h>
#include <kern/clock.h>
#include <kern/thread_call.h>
#include <mach/mach_time.h>
#include "Layout039.hpp"
#include "PortBudget036.hpp"
#include "Activation.hpp"
#include "HostChoice056.hpp"
#include "PeerOffer060.hpp"
#include "Standby.hpp"
#include "Trace035.hpp"
#include "Transition035.hpp"
#include "Ring034.hpp"

extern "C" void pollOriginalIRQ(OSObject *) __asm__("__ZN19AppleThunderboltNHI15handleInterruptEv");
extern "C" void pollTX(void *,int) __asm__("__ZN38AppleThunderboltNHITransmitRingManager22handleInterruptForRingEi");
extern "C" void pollRX(void *,int) __asm__("__ZN37AppleThunderboltNHIReceiveRingManager22handleInterruptForRingEi");

namespace Poll029 {
using Q=asm_native::IRQ25;
#include "Link076.inc"
#include "Bridge046.hpp"
using S=asm_native::Standby;
using Binding=Poll027::Binding;
static bool kind(const OSObject *o,const char *name,unsigned size){
    return o && o->getMetaClass()->getClassSize()==size &&
           !strcmp(o->getMetaClass()->getClassName(),name);
}
static bool exact(IOService *s,const char *name,unsigned size){
    return s && !s->isInactive() && kind(s,name,size);
}
static bool textIs(IOService *s,const char *key,const char *expected){
    OSObject *obj=s->copyProperty(key);
    const auto v=OSDynamicCast(OSString,obj);
    const bool ok=v && v->isEqualTo(expected);
    OSSafeReleaseNULL(obj);
    return ok;
}
static bool board(IOPCIDevice *p){
    if(!p || p->isInactive() || p->getProperty("ASMNativeReady")!=kOSBooleanTrue ||
       p->getProperty("Stage2_CM_Mode") || p->getProperty("IOPCITunnelID") ||
       p->configRead32(0)!=0x24251b21U || p->configRead32(8)>>8!=0x0c0340U ||
       !textIs(p,"acpi-path","IOACPIPlane:/_SB/PCI0@0/GPP7@20001/UP00@0/DP00@0/U4UP@0/U4P3@30000/UHI0@0"))
        return false;
    OSObject *obj=p->copyProperty("TBTFlags");
    const auto flags=OSDynamicCast(OSData,obj);
    const uint32_t tbt=8;
    const bool ok=flags && flags->isEqualTo(&tbt,sizeof(tbt));
    OSSafeReleaseNULL(obj);
    return ok;
}
static Config config(IOPCIDevice *p){
    if(!p || p->isInactive())return {};
    return {p->configRead32(0),p->configRead32(8)>>8,p->configRead32(0x50),
        p->configRead32(0x68),p->configRead16(kIOPCIConfigCommand),
        p->configRead16(0x7c),p->configRead8(0x78)};
}
static bool emptyBridge(IOPCIDevice *port){
    OSIterator *children=port->getChildIterator(gIOServicePlane);
    if(!children)return false;
    auto bridge=OSDynamicCast(IOService,children->getNextObject());
    bool empty=bridge && !bridge->isInactive() && !strcmp(bridge->getMetaClass()->getClassName(),"IOPCI2PCIBridge") && !bridge->getBusyState() &&
        !bridge->getChildEntry(gIOServicePlane) && !children->getNextObject() && children->isValid();
    children->release();
    return empty;
}
class Reservation;
static bool tunnelsIdle(IOPCIDevice *pci,const Reservation &reservation,IOService *ownerHAL);
#include "Reserve039.inc"
static bool tunnelsIdle(IOPCIDevice *pci,const Reservation &reservation,IOService *ownerHAL){
    if(!pci || pci->isInactive())return false;
    auto pp=pci->getProvider();
    auto dp=pp?OSDynamicCast(IOPCIDevice,pp->getProvider()):nullptr;
    auto bus=dp?dp->getProvider():nullptr;
    if(!bus || dp->isInactive() || dp->getFunctionNumber()!=0 || dp->getDeviceNumber()!=3 || dp->configRead32(0)!=0x24231b21U)return false;
    OSIterator *children=bus->getChildIterator(gIOServicePlane);
    if(!children)return false;
    asm_native::EmptyTunnels ports;
    const unsigned attached=reservation.attachedMask();
    if(attached>3 || (attached && (!ownerHAL || !reservation.attachedMatches(pci,ownerHAL)))){children->release();return false;}
    bool ok=true;
    while(auto obj=children->getNextObject()){
        auto p=OSDynamicCast(IOPCIDevice,obj);
        if(!p || p->getDeviceNumber()>1)continue;
        UInt8 linkCap=0;
        const unsigned port=p->getDeviceNumber();
        if(p->isInactive() || p->getBusyState() || p->getFunctionNumber()!=0 ||
           !p->findPCICapability(kIOPCIPCIExpressCapability,&linkCap) || linkCap<0x40 ||
           (linkCap&3) || linkCap>0xe4){ok=false;break;}
        const auto link=p->configRead16(linkCap+0x12),slot=p->configRead16(linkCap+0x1a);
        const bool online=p->getProperty("IOPCIOnline")==kOSBooleanTrue;
        if(attached&(1u<<port)){
            if(!ports.acceptAttached(port,p->configRead32(0),link,slot,online,true)){ok=false;break;}
        }else if(online || p->getProperty("IOPCITunnelBootDefer") || link!=4113 || slot!=0 ||
                 !ports.accept(port,p->configRead32(0),link,emptyBridge(p))){ok=false;break;}
    }
    ok=ok && children->isValid() && ports.ready();
    children->release();
    return ok;
}
struct Lock {
    IOLock *const lock;
    explicit Lock(IOLock *l):lock(l){IOLockLock(lock);}
    ~Lock(){IOLockUnlock(lock);}
    Lock(const Lock &)=delete;
    Lock &operator=(const Lock &)=delete;
};
struct Bar {
    volatile uint32_t *base=nullptr;
    uint32_t read(unsigned o)const{
        const uint32_t value=base[o/4];
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        return value;
    }
    void write(unsigned o,uint32_t value){
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        base[o/4]=value;
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
    }
};
struct Status {
    Record io{};
    uint64_t wanted=0,running=0;
    uint32_t hwMask[2]{},hops=0,miscValue=0;
    unsigned mode=0;
    bool mapped=false,accessible=false;
};
static uint64_t ns(){
    uint64_t now=0;
    absolutetime_to_nanoseconds(mach_absolute_time(),&now);
    return now;
}
}

class ASM4242PollControl;
class ASM4242PollHAL final : public AppleThunderboltHALType4 {
    OSDeclareDefaultStructors(ASM4242PollHAL)
    friend class ASM4242PollControl;
    using Q=Poll029::Q;
    using Id=Poll029::Id;
    using Key=Poll029::Key;
    using Binding=Poll029::Binding;
    using Phase=Poll029::Phase;
    using Fault=Poll029::Fault;
    static constexpr unsigned H=Q::halSize;
    IOLock *lock=nullptr;
    IOMemoryMap *mapping=nullptr;
    Poll029::Bar bar{};
    Poll029::Access io{};
    Poll029::Power power{};
    friend struct PCI030::Lease;
    PCI030::Lease lease{};
    uint64_t busyChannels=0;
    bool retained=false;
    bool accessible=false;
    unsigned coldDenials=0;
    uint32_t hw[2]{},hops=0,miscValue=0;
    // Weak identities compared only. Control retains NHI until gated detach.
    Binding session{};
    const IOService *identity=nullptr;
    bool queued=false;
    void deny(){__atomic_fetch_add(&coldDenials,1U,__ATOMIC_RELAXED);}
    unsigned denied()const{return __atomic_load_n(&coldDenials,__ATOMIC_RELAXED);}
    IOPCIDevice *provider()const{return OSDynamicCast(IOPCIDevice,getProvider());}
    bool tied(const IOService *n)const{
        return n && Q::matches(this,H,n,n,pollOriginalIRQ) &&
            Q::field<const void *,0xa8,H>(this)==n && Q::field<const void *,0xe8,H>(this)==n &&
            Q::field<Id,0xe0,H>(this) && !Q::field<Id,0x188,H>(this) &&
            !Q::field<Id,0x190,H>(this) && !Q::field<Id,0x198,H>(this) &&
            !Q::field<Id,0x1a0,H>(this) && !Q::field<uint8_t,0x98,H>(this) &&
            Q::field<const void *,0xa0,H>(this)==getWorkLoop();
    }
    PM035::Transition pm{};
    Poll029::Reservation reservation{};
    friend class ASM4242PCIHold;
    HostChoice056::Choice choice056{},choice078{};
#include "Session078.hpp"
    Session078 dual078{};
    PeerOffer060::Session peer061{};
    // The existing lock protects these software fields. Never acquire it
    // around a registry operation, a client callback, a clock or a probe.
    Id peerSession061=0;
    uint32_t tx061=0,rx061=0;
    __attribute__((noinline)) bool sameRings061(bool initial,const Poll029::Bridge046 *net=nullptr,Poll029::Bridge046::Rings *pair=nullptr){
        if((initial && net) || bool(net)!=bool(pair))return false;

        if(!lock || denied())return false;
        Poll029::Lock guard(lock);
        if(!accessible || !bar.base || !io.active() || !io.generation || io.record.rejected ||
           (!net && io.mask!=Poll029::control) || hw[0] || hw[1] || miscValue || hops!=Poll029::paths)return false;
        for(unsigned i=0;i<Poll029::count;++i)
            if(io.ch[i].running()!=bool(io.mask & Key{i}.flag()) || (pair && io.ch[i].clearPending))return false;
        if(net && !net->pair(io,*pair))return false;
        const auto tx=io.ch[0].epoch,rx=io.ch[Poll029::paths].epoch;
        if(!tx || !rx)return false;
        if(initial && !peerSession061){peerSession061=io.generation;tx061=tx;rx061=rx;}
        return peerSession061==io.generation && tx==tx061 && rx==rx061;
    }
    bool confirm046(const Poll029::Bridge046 &bridge){
        Poll029::Bridge046::Rings now{};
        return sameRings061(false,bridge.link?&bridge:nullptr,bridge.link?&now:nullptr) && now.same(bridge.rings);
    }
    __attribute__((noinline)) bool reservedAndIdle(){
        auto wl=getWorkLoop();
        auto p=provider();
        return wl && wl->inGate() && p && !p->isInactive() && reservation.validate(p) &&
               Poll029::tunnelsIdle(p,reservation,this);
    }
    bool parentReady(IOPCIDevice *p)const{
        // The normal cold, live and teardown paths still require state 2.
        const auto current=p->getPowerState();
        if(!pm.scope)return current==2;
        return pm.valid(power,current,p->getDesiredPowerState()) &&
               p->configRead16(0x7c)==0 && p->configRead8(0x78)==1;
    }
    bool attached(IOPCIDevice *p)const{
        return p && !isInactive() && !p->isInactive() && getProvider()==p &&
            Q::field<const void *,0x180,H>(this)==p && Q::field<const void *,0x88,H>(this)==p &&
            p->isOpen(this) && parentReady(p) && Poll029::board(p) &&
            Poll029::textIs(const_cast<ASM4242PollHAL *>(this),"Hardware Owner","AppleThunderboltNHI") &&
            Poll029::textIs(const_cast<ASM4242PollHAL *>(this),"CFBundleIdentifier","dev.zzzyy678.ASM4242CM") &&
            p->getDeviceNumber()==0 && p->getFunctionNumber()==0;
    }
    // PCI config and mapping checks never run while the MMIO lock is held.
    PCI030::Picture picture()const{
        PCI030::Picture v{};
        auto p=provider();
        if(!p || p->isInactive() || !getWorkLoop() || !getWorkLoop()->inGate())return v;
        v.owner=reinterpret_cast<Id>(p);
        v.cfg=Poll029::config(p);
        v.status=p->configRead16(kIOPCIConfigStatus);
        v.map.bar=p->configRead32(kIOPCIConfigBaseAddress0);
        v.map.upper=p->configRead32(kIOPCIConfigBaseAddress1);
        UInt8 cap=0;
        if(!p->findPCICapability(kIOPCIPCIExpressCapability,&cap) || cap<0x40 ||
           (cap&3) || cap>0xf4)return v;
        v.express=p->configRead16(cap+0x0a);
        if(mapping){
            v.map.address=mapping->getVirtualAddress();
            v.map.physical=mapping->getPhysicalAddress();
            v.map.length=mapping->getLength();
            if(bar.base && v.map.address!=reinterpret_cast<Id>(bar.base))return v;
        }
        v.sameOwner=v.map.bar==(Budget036::nhiBars[2]|4U) && !v.map.upper &&
                    attached(p) && p->configRead16(kIOPCIConfigCommand)==v.cfg.command &&
                    (!origin.owner || origin.same(v));
        return v;
    }
    __attribute__((noinline)) void command(uint16_t value){
        static_assert(kIOPCIConfigCommand==4 && kIOPCIConfigStatus==6 &&
                      kIOPCICommandInterruptDisable==0x400);
        auto p=provider();
        if(!lease.busy || lease.interrupted || !getWorkLoop() || !getWorkLoop()->inGate() ||
           !p || p->isInactive() || reinterpret_cast<Id>(p)!=lease.entry.owner ||
           !p->isOpen(this) || !parentReady(p) || !lease.writes || lease.writes>4 ||
           lease.asked[lease.writes-1]!=value ||
           (value!=PCI030::off && value!=PCI030::memory && value!=PCI030::master) ||
           p->configRead16(kIOPCIConfigStatus)!=0x10 ||
           p->configRead16(kIOPCIConfigCommand)!=lease.before[lease.writes-1] ||
           lease.interrupted)return;
        p->configWrite16(kIOPCIConfigCommand,value);
    }
#include "Events035.inc"
    bool readyFor(uint16_t want){
        if(!getWorkLoop() || !getWorkLoop()->inGate())return trace.reject(Gate::Loop);
        if(!mapping)return trace.reject(Gate::Mapping);
        if(!identity || !tied(identity))return trace.reject(Gate::Identity);
        if(identity->isInactive() || identity->getProvider()!=this)return trace.reject(Gate::Inactive);
        if(!session.valid())return trace.reject(Gate::Session);
        if(denied() || power.denied)return trace.reject(Gate::Denied);
        if(!reservedAndIdle())return trace.reject(Gate::Bridges);
        if(Q::field<Id,0xf0,H>(this))return trace.reject(Gate::Previous);
        if(want!=PCI030::memory && want!=PCI030::master)return trace.reject(Gate::Stage);
        if(!queued)return trace.reject(Gate::Queue);
        if(power.phase!=Phase::Armed || !power.pmAttempt || !power.initialOff || !power.wakeSent ||
           power.entered || !Q::field<uint8_t,0x130,H>(this))return trace.reject(Gate::Flags);
        if(Poll029::ns()>=power.deadline)return trace.reject(Gate::Deadline);
        if(want==PCI030::memory)return unchangedOff();
        return true;
    }
    bool stopped(){
        Poll029::Lock guard(lock);
        if(!bar.base || accessible || !io.quiescent())return trace.reject(Gate::Access);
        if(!quiet())return trace.reject(Gate::Mask);
        busyChannels=0;
        for(unsigned i=0;i<Poll029::count;++i){
            if(bar.read(Key{i}.option())&Poll029::enable)busyChannels|=1ULL<<i;
        }
        if(busyChannels)return trace.reject(Gate::Channels);
        return quiet() || trace.reject(Gate::Mask);
    }
    // Caller holds the MMIO lock. All four observations are read-only.
    bool quiet(){
        hops=bar.read(Poll029::cap);
        miscValue=bar.read(Poll029::misc);
        hw[0]=bar.read(Poll029::imr);
        hw[1]=bar.read(Poll029::imr+4);
        return hops==Poll029::paths && !miscValue && !hw[0] && !hw[1];
    }
    bool stillQuiet(){
        Poll029::Lock guard(lock);
        return accessible && io.active() && quiet();
    }
    void snapshot(Poll029::Status &out,Flow034::Snapshot &flow,Flow047::Snapshot &flows){
        Poll029::Lock guard(lock);
        out.io=io.record;out.wanted=io.mask;out.mode=unsigned(io.mode);
        out.mapped=bar.base!=nullptr;out.accessible=accessible;
        out.hwMask[0]=hw[0];out.hwMask[1]=hw[1];out.hops=hops;out.miscValue=miscValue;
        for(unsigned j=0;j<Poll029::count;++j)if(io.ch[j].running())out.running|=1ULL<<j;
        if(flows.tick)flows.finish(io,accessible);
        // A manager callback may have rebuilt the very same hop. Its
        // subscription bit alone cannot authenticate the sampled epoch.
        // Drop only superseded samples from this poll. Preserve history
        // on ordinary detach between polls. No I/O or publication here.
        if(flow.tick){
            for(unsigned dir=0;dir<2;++dir){
                auto &point=dir?flow.rx:flow.tx;
                if(point.tick!=flow.tick)continue;
                Key k{dir*Poll029::paths+unsigned(point.hop)};
                if(!accessible || !io.current(k,uint32_t(point.epoch)))point={};
            }
        }
    }
    bool install(IOPCIDevice *p,const IOService *n,Binding b){
        if(power.phase!=Phase::Enabling || !getWorkLoop()->inGate() || !b.valid() ||
           b.owner!=reinterpret_cast<Id>(n) || mapping || !tied(n) || p!=provider() ||
           !picture().cold())return false;
        mapping=p->mapDeviceMemoryWithIndex(0);
        if(!mapping || !picture().valid(PCI030::off) || !tied(n))return false;
        const auto address=mapping->getVirtualAddress();
        {
            Poll029::Lock guard(lock);
            if(io.record.rejected || accessible || bar.base || !io.quiescent())return false;
            bar.base=reinterpret_cast<volatile uint32_t *>(address);
        }
        // The PCI provider can leave D0 when the Apple HAL first registers
        // for power management. Do not carry an enabled BAR across that gap.
        origin=picture();
        if(!origin.valid(PCI030::off))return false;
        identity=n;session=b;
        event(Event::Bound,&origin);
        return true;
    }
    bool begin(){
        {
            Poll029::Lock guard(lock);
            if(!bar.base || accessible || io.record.rejected || io.mode!=Poll029::Mode::Cold)
                return trace.reject(Gate::Rejected);
        }
        const auto v=picture();
        event(Event::Wake,&v);
        if(!origin.same(v))return trace.reject(Gate::Changed);
        if(v.cfg.command!=PCI030::off)return trace.reject(Gate::Nonzero);
        if(!v.valid(PCI030::off))return trace.reject(Gate::Pci);
        const bool decode=lease.decode(*this);
        event(Event::Decode,&lease.entry);
        if(!decode){
            power.note(lease.first==PCI030::Issue::NotIdle?Fault::Busy:Fault::Map);
            return false;
        }
        if(!lease.entry.same(origin))return trace.reject(Gate::Changed);
        const bool transfer=lease.dma(*this);
        event(Event::Master);
        if(!transfer || !lease.live() || !readyFor(PCI030::master) ||
           !lease.check(*this,PCI030::master))return false;
        Poll029::Lock guard(lock);
        if(!bar.base || accessible || io.record.rejected || !quiet() || !Poll029::idle(bar) ||
           !io.begin(session.generation,Poll027::channels))return trace.reject(Gate::Access);
        accessible=true;
        return true;
    }
    bool beginPM(){
        auto p=provider();
        if(!p || p->isInactive() || !p->isOpen(this) || reinterpret_cast<Id>(p)!=origin.owner ||
           !pm.open(power,p->getPowerState(),p->getDesiredPowerState())){
            trace.reject(Gate::Parent);
            const auto v=picture();event(Event::Wake,&v);
            return false;
        }
        // The narrow exception cannot reach a callback to the NHI, a
        // timer, or normal shutdown. The full PCI030 checks still apply.
        const bool ok=begin() && parentReady(p) && !p->isInactive() && p->isOpen(this);
        pm.close();
        if(!ok && trace.first==Gate::Ready && lease.first==PCI030::Issue::None)
            return trace.reject(Gate::Parent);
        return ok;
    }
    void drain(Fault why){
        peer061.close();
        dual078.close();choice078.close();choice056.close();
        power.drain(why);
        Poll029::Lock guard(lock);
        io.drain();
    }
    // No speculative PCI return on a publication timeout. Keep Apple's
    // disable path available. Normal stop still has to prove quiescence.
    void pauseStartup(Fault why){
        drain(why);
        retained=lease.holds();
        event(Event::Lost);
    }
    // Close only after the Apple owner has stopped all rings. No direct
    // descriptor manipulation or release of memory owned by Apple.
    void finish(Fault why,bool terminal=true){
        drain(why);
        bool stopped=false;
        {
            Poll029::Lock guard(lock);
            stopped=io.quiescent() && (!io.mapped() || io.close());
            if(!stopped && !terminal)return; // Apple can still deliver its stop writes.
            accessible=false;
            if(!stopped)power.note(Fault::StillRunning);
        }
        power.finish(why);
        if(!lease.giveBack(*this,stopped))power.note(Fault::Stop);
        retained=lease.holds() || !stopped;
        event(Event::Finish);
    }
    uint64_t selected(){
        Poll029::Lock guard(lock);
        return accessible && io.active()?io.mask:0;
    }
    Poll029::SampleResult sample(Binding b,Key k,Poll029::Image &im){
        using Result=Poll029::SampleResult;
        Poll029::Lock guard(lock);
        if(!accessible || !b.valid() || !b.same(session) || io.generation!=b.generation ||
           !io.active() || !k.valid() || !(io.admission&k.flag()))return Result::Invalid;
        // An earlier manager callback can unsubscribe a later ring from
        // this poll's selection. Classify under the same lock as sampling,
        // never by rechecking the mask after a failed hardware read.
        if(!(io.mask&k.flag()))return Result::Withdrawn;
        return io.sample(bar,k,im)?Result::Ready:Result::Invalid;
    }
    bool current(Key k,uint32_t epoch){
        Poll029::Lock guard(lock);
        return accessible && io.current(k,epoch);
    }
    void unsupported(unsigned offset,unsigned why){
        if(!lock){deny();return;}
        Poll029::Lock guard(lock);io.reject(offset,why);
    }
    static IOReturn powerGated(OSObject *obj,void *arg,void *what,void *,void *){
        auto h=static_cast<ASM4242PollHAL *>(obj);
        if(!h->getWorkLoop()->inGate())return IOPMAckImplied;
        const auto n=reinterpret_cast<unsigned long>(arg);
        if(n<3 && h->power.forward()){h->peer061.close();h->dual078.close();}
        auto change=h->power.state(n);
        h->pm.note(h->power,what==static_cast<IOService *>(h));
        h->event(Event::PM);
        switch(change){
        case Poll029::Change::Start:
            if(!h->beginPM()){
                h->event(Event::Deny);
                h->finish(Fault::BeforeWake);return IOPMAckImplied;
            }
            h->event(Event::Access);
            if(!h->power.enter(true,Poll029::ns())){
                h->trace.reject(Gate::Power);
                h->finish(Fault::BeforeWake);return IOPMAckImplied;
            }
            break;
        case Poll029::Change::Down:h->drain(Fault::None);break;
        default:return IOPMAckImplied;
        }
        // The Apple routine can sleep on a command gate and re-enter this
        // work loop. The MMIO lock must not span it or any Apple callback.
        if(n==3)h->pm.inside=true;
        h->event(Event::BeforeApple);
        auto result=h->AppleThunderboltGenericHAL::setPowerState(n,static_cast<IOService *>(what));
        if(n==3)h->pm.endCall(h->power,Poll029::ns());
        h->event(Event::AfterApple);
        if(n==3 && h->power.forward() && h->pm.timerLost)h->pauseStartup(Fault::Timer);
        if(n==3 && h->power.phase==Phase::Entering)h->drain(Fault::Wake);
        if(n<3 && h->power.phase==Phase::Draining)h->finish(Fault::None,false);
        return result;
    }
    static IOReturn stopping(OSObject *o,void *terminal,void *,void *,void *){
        auto h=static_cast<ASM4242PollHAL *>(o);
        if(terminal)h->finish(Fault::None);
        else h->drain(Fault::None);
        return kIOReturnSuccess;
    }
    void transition(bool terminal){
        peer061.close();
        dual078.close();choice078.close();choice056.close();
        auto loop=getWorkLoop();
        if(loop && lock)loop->runAction(stopping,this,terminal?this:nullptr);
    }
    IOReturn requestWake(){
        if(!getWorkLoop()->inGate() || !queued || !power.request())return kIOReturnNotReady;
        pm.arm();
        event(Event::Requested);
        AppleThunderboltGenericHAL::forcePowerState(3UL);
        return power.polling()?kIOReturnSuccess:kIOReturnNotReady;
    }
    IOReturn registerDriver(){
        if(!getWorkLoop()->inGate() || power.phase!=Phase::Enabling || !session.valid() ||
           lease.writes || !unchangedOff())return kIOReturnNotReady;
        event(Event::Register);
        auto rc=AppleThunderboltGenericHAL::enable();
        const bool armed=power.arm(rc==kIOReturnSuccess && tied(identity) && !lease.writes,
            Poll029::ns()+10000000000ULL);
        event(Event::Registered);
        if(!armed)return rc?rc:kIOReturnNotReady;
        return kIOReturnSuccess;
    }
public:
    bool start(IOService *device) override {
        auto p=OSDynamicCast(IOPCIDevice,device);
        if(!Poll029::board(p) || p->isOpen() || lock || !Poll029::Link076::valid(this) ||
           getMetaClass()->getClassSize()!=sizeof(ASM4242PollHAL))return false;
        lock=IOLockAlloc();
        if(!lock)return false;
        setProperty("ASMPollMode","0.4.8d10 standby");
        return AppleThunderboltHALType4::start(device);
    }
    IOReturn enable() override {deny();return kIOReturnNotPermitted;}
    IOReturn enablePowerManagement() override {
        auto loop=getWorkLoop();
        if(!loop || !loop->inGate() || !power.registerPM())return kIOReturnNotPermitted;
        return AppleThunderboltIntelPCIHAL::enablePowerManagement();
    }
    void forcePowerState(unsigned long n) override {
        auto loop=getWorkLoop();
        if(loop && loop->inGate() && power.allowInitialOff(n))
            AppleThunderboltGenericHAL::forcePowerState(0UL);
        else deny();
    }
    IOReturn setPowerState(unsigned long n,IOService *what) override {
        auto loop=getWorkLoop();
        if(!loop || !lock)return IOPMAckImplied;
        return loop->runAction(powerGated,this,reinterpret_cast<void *>(n),what);
    }
    IOReturn poweredStart() override {
        auto loop=getWorkLoop();
        if(!loop || !loop->inGate() || !power.start()){
            deny();return kIOReturnNotPermitted;
        }
        // Never call Type4/Intel poweredStart. Those install and unmask
        // a real interrupt source. All fallible setup preceded PM dispatch.
        choice078.open();choice056.open();
        event(Event::Powered);
        registerService(kIOServiceAsynchronous);
        return kIOReturnSuccess;
    }
    uint32_t registerRead32(unsigned o) override {
        if(!lock){deny();return 0;}
        Poll029::Lock guard(lock);
        if(!accessible){io.reject(o,11);return o==Poll029::cap?0:~0U;}
        return io.read(bar,o);
    }
    void registerWrite32(unsigned o,unsigned v) override {
        if(!lock){deny();return;}
        Poll029::Lock guard(lock);
        if(!accessible){io.reject(o,12);return;}
        io.write(bar,o,v);
    }
    uint16_t registerRead16(unsigned o) override {unsupported(o,13);return 0xffff;}
    uint8_t registerRead8(unsigned o) override {unsupported(o,14);return 0xff;}
    void registerWrite16(unsigned o,unsigned short) override {unsupported(o,15);}
    void registerWrite8(unsigned o,unsigned char) override {unsupported(o,16);}
    void earlyWake() override {
        AppleThunderboltIntelPCIHAL::earlyWake();
        pm.completed();
    }
    void lateSleep() override {
        transition(false);
        AppleThunderboltGenericHAL::lateSleep();
        transition(true);
    }
    void systemWillShutdown(IOOptionBits reason) override {
        transition(false);
        AppleThunderboltGenericHAL::systemWillShutdown(reason);
        transition(true);
    }
    void stop(IOService *p) override {
        transition(true);
        AppleThunderboltGenericHAL::stop(p);
    }
    void free() override {
        // At final release no work-loop client or PCI configuration handler
        // may access our BAR. Never unmap under a still-running channel.
        if(mapping && (retained || lease.holds() || !io.quiescent())){
            IOLog("ASM4242PollHAL: PCI return incomplete, preserving BAR map\n");
        }else OSSafeReleaseNULL(mapping);
        if(lock){IOLockFree(lock);lock=nullptr;}
        AppleThunderboltHALType4::free();
    }
};
OSDefineMetaClassAndStructors(ASM4242PollHAL,AppleThunderboltHALType4)
#include "PortTrace037.hpp"
#include "PeerScope061.inc"
#include "Control039.inc"
#include "PCIHold037.inc"
