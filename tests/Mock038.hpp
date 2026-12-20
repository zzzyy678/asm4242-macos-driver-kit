#pragma once
// Test doubles for the assembled driver. No hardware or Apple code here.
// Use synthetic storage at the measured offsets only inside this process.
#include "Trace035.hpp"
#include "PortBudget036.hpp"
#include "Transition035.hpp"
#include "Ring034.hpp"
#include "Activation.hpp"
#include "HostChoice056.hpp"
#include "PeerOffer060.hpp"
#include "Standby.hpp"
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cstdio>
#include <string>
#include <map>
#include <utility>
#include <vector>
#include <array>
#include <functional>
#include <memory>
#include <type_traits>
#include <set>
using UInt8=uint8_t;
using SInt32=int32_t;
using IOReturn=int;
using IOOptionBits=unsigned;
using AbsoluteTime=uint64_t;
enum {kIOReturnSuccess=0,IOPMAckImplied=0,kIOReturnNotReady=2,kIOReturnNotPermitted,
    kIOReturnNotPrivileged,kIOReturnBadArgument,kIOReturnNoResources,kIOClientPrivilegeAdministrator,
    kIOPCIConfigCommand=4,kIOPCIConfigStatus=6,kIOPCICommandInterruptDisable=0x400,kIOPCIConfigBaseAddress0=16,kIOPCIConfigBaseAddress1=20,kIOPCIPCIExpressCapability=0x10,
    kIOServiceAsynchronous=1,gIOServicePlane=1,THREAD_AWAKENED=1,THREAD_ABORTSAFE,THREAD_TIMED_OUT,
    kMillisecondScale=1000000};
struct IOWorkLoop;
static bool gated(const IOWorkLoop *);
struct IOService;
struct OSObject;
using IORegistryEntry=OSObject;
struct IOTimerEventSource;
struct OSIterator;
enum {gIODTPlane=2};
struct IOLock{};
static int held=0,warnings=0,failAllocate=0;
static IOLock *IOLockAlloc(){return failAllocate?nullptr:new IOLock;}
static void IOLockFree(IOLock *l){assert(!held);delete l;}
static void IOLockLock(IOLock *l){assert(l && !held);++held;}
static void IOLockUnlock(IOLock *l){assert(l && held==1);--held;}
static bool administrator=true;
static int current_task(){return 1;}
struct IOUserClient {
    static IOReturn clientHasPrivilege(int,int){return administrator?0:1;}
};
static uint64_t nowNS=1000000000;
static uint64_t mach_absolute_time(){return nowNS;}
static void absolutetime_to_nanoseconds(uint64_t a,uint64_t *b){*b=a;}
static void clock_interval_to_deadline(unsigned n,unsigned scale,uint64_t *d){*d=nowNS+uint64_t(n)*scale;}
#define IOLog(...) (++warnings)
#define OSDeclareDefaultStructors(x)
#define OSDefineMetaClassAndStructors(x,y)
#define OSSafeReleaseNULL(p) do{if(p)(p)->release();(p)=nullptr;}while(0)
template<class T,class V>static auto cast(V *p){return dynamic_cast<std::conditional_t<std::is_const_v<V>,const T,T> *>(p);}
#define OSDynamicCast(T,p) cast<T>(p)
struct Meta {
    uint64_t entry=0;
    std::string name;
    unsigned size=0,refs=1,power=0,busy=0,publications=0;
    bool inactive=false;
    IOService *provider=nullptr;
    IOWorkLoop *wl=nullptr;
    std::map<std::string,OSObject *> props;
    std::map<std::string,uint64_t> counters;
    std::map<std::string,std::string> texts;
    std::vector<OSObject *> children;
    std::vector<uint32_t> events;
    std::vector<uint64_t> flow,portHistory,txWait,rings043,flows047;
    bool losePortHistory=false;
    std::string loseNumber;
    std::function<void(const char*)> copyHook;
    std::function<void()> historyHook;
    std::function<void(unsigned)> snapshotHook;
    bool failCopy=false;
    unsigned tables=0,linkGetters=0,slotGetters=0;
    bool loseFlow=false,loseFlows047=false,startFails=false;
    OSObject *otherParent=nullptr,*dtParent=nullptr;
    std::vector<OSObject *> dtChildren;
    int badIterator=0,missingIterator=0;
    bool noDTFirst=false;
    std::function<void()> dtCopyHook;
    const char *getClassName()const{return name.c_str();}
    unsigned getClassSize()const{return size;}
};
static bool invalidate038=false,missingIterator038=false,denyStamp038=false,denyFlags038=false;
static std::function<void()> duringPublish038;
static std::string propertyFail038;
static unsigned num038=0,denyNum038=0;
struct OSObject {
    static OSObject *fromPath(const char *);
    uint64_t getRegistryEntryID()const{return m->entry;}
    OSObject *copyParentEntry(int plane)const{
        assert(plane==gIODTPlane);
        auto p=m->dtParent;if(p)p->retain();
        return p;
    }
    OSIterator *getChildIterator(int);
    OSObject *copyChildEntry(int plane)const{
        assert(plane==gIODTPlane);
        if(m->dtCopyHook)m->dtCopyHook();
        auto p=m->dtChildren.empty() || m->noDTFirst?nullptr:m->dtChildren.front();
        if(p)p->retain();
        return p;
    }
    OSObject *copyProperty(const char *key){
        if(m->copyHook)m->copyHook(key);
        auto value=m->props.count(key)?m->props.at(key):nullptr;
        if(value)value->retain();
        return value;
    }
    std::unique_ptr<Meta> m{new Meta};
    virtual ~OSObject()=default;
    const Meta *getMetaClass()const{return m.get();}
    void retain(){assert(!held);++m->refs;}
    void release(){assert(!held && m->refs);if(!--m->refs)delete this;}
    void describe(const char *name,unsigned n){m->name=name;m->size=n;}
    template<class T>void put(unsigned off,T v){
        assert(off>=sizeof(OSObject) && off+sizeof(T)<=m->size);
        std::memcpy(reinterpret_cast<unsigned char *>(this)+off,&v,sizeof(v));
    }
};
static_assert(sizeof(OSObject)==16);
static OSObject truth;
static auto kOSBooleanTrue=&truth;
struct OSNumber:OSObject {
    uint64_t value;
    static OSNumber *withNumber(uint64_t n,unsigned w){
        assert(w==32);return ++num038==denyNum038?nullptr:new OSNumber(n);
    }
    uint32_t unsigned32BitValue()const{return uint32_t(value);}
    explicit OSNumber(uint64_t n):value(n){}
    uint64_t unsigned64BitValue()const{return value;}
};
struct OSString:OSObject {
    std::string value;
    OSString(const char *v):value(v){}
    bool isEqualTo(const char *s){return value==s;}
};
struct OSData:OSObject {
    static OSData *withBytes(const void *v,unsigned n){
        if(denyFlags038)return nullptr;
        auto result=new OSData;result->payload.resize(n);
        memcpy(result->payload.data(),v,n);return result;
    }
    uint32_t flags=8;
    std::vector<uint8_t> payload;
    bool noBytes073=false;
    void *getBytesNoCopy(){return noBytes073?nullptr:payload.data();}
    unsigned getLength()const{return payload.empty()?4:unsigned(payload.size());}
    bool isEqualTo(const void *v,unsigned n){
        if(payload.empty())return n==4 && !memcmp(&flags,v,4);
        return n<=payload.size() && !memcmp(payload.data(),v,n);
    }
};
static unsigned tables065=0;
struct OSDictionary:OSObject {
    bool ownedTable=false;
    ~OSDictionary() override {
        if(ownedTable){
            assert(tables065);
            --tables065;
            for(const auto &pair:m->props)pair.second->release();
        }
    }
    unsigned getCount(){return m->props.size();}
    OSObject *getObject(const char *s){return m->props.count(s)?m->props.at(s):nullptr;}
};
struct OSIterator:OSObject {
    unsigned pos=0;
    explicit OSIterator(const std::vector<OSObject *> &v){m->children=v;}
    OSObject *getNextObject(){return pos<m->children.size()?m->children[pos++]:nullptr;}
    bool valid=true;
    bool isValid()const{return valid && !invalidate038;}
};
OSIterator *OSObject::getChildIterator(int plane){
    assert(plane==gIODTPlane || plane==gIOServicePlane);
    if(missingIterator038 || m->missingIterator==plane)return nullptr;
    auto it=new OSIterator(plane==gIODTPlane?m->dtChildren:m->children);
    it->valid=m->badIterator!=plane;
    return it;
}
struct OSArray:OSObject {
    unsigned getCount()const{return m->children.size();}
    OSObject *getObject(unsigned i)const{assert(i<getCount());return m->children[i];}
};
struct IOService:OSObject {
    unsigned desired=2;
    unsigned char prefix[0x88-sizeof(OSObject)-sizeof(desired)]{};
    virtual IOService *probe(IOService *,SInt32 *){return this;}
    virtual bool start(IOService *p){m->provider=p;return !m->startFails;}
    OSObject *copyParentEntry(int plane)const{
        if(plane==gIODTPlane)return OSObject::copyParentEntry(plane);
        assert(plane==gIOServicePlane);
        OSObject *p=m->otherParent?m->otherParent:m->provider;
        if(p)p->retain();
        return p;
    }
    virtual void stop(IOService *){}
    virtual void free(){}
    virtual IOReturn setProperties(OSObject *){return -1;}
    IOWorkLoop *getWorkLoop()const{return m->wl;}
    uint64_t getRegistryEntryID()const{return m->entry;}
    IOService *getProvider()const{return m->provider;}
    unsigned getPowerState()const{return m->power;}
    unsigned getDesiredPowerState()const{return desired;}
    unsigned getBusyState()const{return m->busy;}
    bool isInactive()const{return m->inactive;}
    OSIterator *getChildIterator(int plane){return OSObject::getChildIterator(plane);}
    OSObject *getChildEntry(int){return m->children.empty()?nullptr:m->children[0];}
    OSObject *getProperty(const char *s){
        if(!strcmp(s,"IOPCIExpressLinkStatus"))++m->linkGetters;
        if(!strcmp(s,"IOPCIExpressSlotStatus"))++m->slotGetters;
        return m->props.count(s)?m->props.at(s):nullptr;
    }
    OSDictionary *dictionaryWithProperties(){
        assert(!held);
        ++m->tables;
        if(m->snapshotHook)m->snapshotHook(m->tables);
        if(m->failCopy)return nullptr;
        auto d=new OSDictionary();
        d->m->props=m->props;
        for(const auto &pair:d->m->props)pair.second->retain();
        ++tables065;d->ownedTable=true;
        return d;
    }
    OSObject *copyProperty(const char *s){if(m->copyHook)m->copyHook(s);auto x=getProperty(s);if(x)x->retain();return x;}
    bool setProperty(const char *name,OSObject *o){
        assert(!held && o);if(propertyFail038==name)return false;
        assert(!getProperty(name));o->retain();m->props[name]=o;return true;
    }
    void removeProperty(const char *name){
        auto obj=getProperty(name);assert(obj);m->props.erase(name);obj->release();
    }
    void setProperty(const char *s,const char *v){assert(!held);m->texts[s]=v;}
    bool setProperty(const char *s,uint64_t v,unsigned){
        assert(!held);
        if(!std::strncmp(s,"ASM037Port",10))assert(gated(m->wl));
        if(m->loseNumber==s)return false;
        m->counters[s]=v;return true;
    }
    bool setProperty(const char *name,void *p,unsigned n){
        if(std::string(name)=="ASM048FirstRefusal" || std::string(name)=="ASM048Departed"){
            assert(n==(std::string(name)=="ASM048Departed"?4u:32u) && !held && !getProperty(name));
            if(propertyFail038==name)return false;
            auto d=new OSData;d->payload.resize(n);memcpy(d->payload.data(),p,n);
            m->props[name]=d;return true;
        }
        if(std::string(name)=="ASM040PreparedIDs"){
            assert(n==112 && !held && !getProperty(name));if(denyStamp038)return false;
            auto obj=new OSData;obj->payload.resize(n);memcpy(obj->payload.data(),p,n);
            m->props[name]=obj;return true;
        }
        if(std::string(name)=="ASM040Placeholders" || std::string(name)=="ASM048Bridges"){
            assert(n==16 && !held && !getProperty(name));
            if(propertyFail038==name)return false;
            auto d=new OSData;d->payload.resize(n);memcpy(d->payload.data(),p,n);
            m->props[name]=d;return true;
        }
        if(std::string(name)=="ASM048AttachedWitness"){
            assert(n==216 && !held && !getProperty(name));
            if(propertyFail038==name)return false;
            auto d=new OSData;d->payload.resize(n);memcpy(d->payload.data(),p,n);
            m->props[name]=d;return true;
        }
        if(std::string(name)=="ASM037PortHistory"){
            assert(!held && gated(m->wl) && n && n%160==0 && n<=24*160);
            auto &v=m->portHistory;
            assert(n>v.size()*8 && (v.empty() || !std::memcmp(v.data(),p,v.size()*8)));
            if(m->historyHook)m->historyHook();
            if(m->losePortHistory)return false;
            v.resize(n/8);std::memcpy(v.data(),p,n);
            return true;
        }
        if(std::string(name)=="ASM044Init"){
            assert(n==4*8);
            return true;
        }
        if(std::string(name)=="ASM043Rings"){
            assert(n==21*8);
            m->rings043.resize(n/8);std::memcpy(m->rings043.data(),p,n);
            return true;
        }
        if(std::string(name)=="ASM042TxWait"){
            assert(!held && n==7*8 && gated(m->wl));
            m->txWait.resize(n/8);std::memcpy(m->txWait.data(),p,n);
            return true;
        }
        if(std::string(name)=="ASM047Flows"){
            assert(!held && n==sizeof(Flow047::Snapshot) && gated(m->wl));
            if(m->loseFlows047)return false;
            m->flows047.resize(n/8);std::memcpy(m->flows047.data(),p,n);
            return true;
        }
        if(std::string(name)=="ASM034Flow"){
            assert(!held && n==sizeof(Flow034::Snapshot) && gated(m->wl));
            if(m->loseFlow)return false;
            m->flow.resize(n/8);std::memcpy(m->flow.data(),p,n);
            return true;
        }
        assert(!held && std::string(name)=="ASM035WakeHistory" && n%104==0 && n<=28*104);
        const auto a=static_cast<uint32_t *>(p);
        assert(m->events.size()+26==n/4 && !memcmp(m->events.empty()?a:m->events.data(),a,m->events.size()*4));
        m->events.assign(a,a+n/4);
        return true;
    }
    void registerService(unsigned){assert(!held);if(duringPublish038)duringPublish038();++m->publications;}
};
static_assert(sizeof(IOService)==0x88);
struct IOEventSource:OSObject{
    IOWorkLoop *getWorkLoop(){return m->wl;}
};
struct IOWorkLoop:OSObject {
    using Action=IOReturn(*)(OSObject *,void *,void *,void *,void *);
    std::set<IOEventSource *> sources;
    bool gate=false,thread=false;
    unsigned add=0,failAdd=0;
    bool inGate()const{return gate;}
    bool onThread()const{return thread;}
    int addEventSource(IOEventSource *e){
        assert(!held && !e->m->wl);
        if(++add==failAdd)return -1;
        assert(sources.insert(e).second);e->m->wl=this;e->retain();return 0;
    }
    void removeEventSource(IOEventSource *e){
        assert(!held && e->m->wl==this && sources.erase(e)==1);
        e->m->wl=nullptr;e->release();
    }
    int runAction(Action f,OSObject *t,void *a=nullptr,void *b=nullptr){
        assert(!held);auto prev=std::exchange(gate,true);
        auto rc=f(t,a,b,nullptr,nullptr);gate=prev;return rc;
    }
};
static bool gated(const IOWorkLoop *loop){return loop && loop->inGate();}
static IOTimerEventSource *lastTimer=nullptr;
struct IOTimerEventSource:IOEventSource {
    using Action=void(*)(OSObject *,IOTimerEventSource *);
    OSObject *target;
    Action fn;
    bool scheduled=false,fail=false;
    uint64_t delay=0;
    static IOTimerEventSource *timerEventSource(OSObject *o,Action f){
        auto p=new IOTimerEventSource;p->target=o;p->fn=f;return lastTimer=p;
    }
    int setTimeoutUS(unsigned us){
        assert(!held && !scheduled && us);
        if(fail)return -1;
        delay=us*1000ULL;scheduled=true;return 0;
    }
    int setTimeoutMS(unsigned ms){return setTimeoutUS(ms*1000);}
    void cancelTimeout(){scheduled=false;}
    void tick(){
        assert(!held && scheduled && m->wl);
        auto l=m->wl;
        auto gate=std::exchange(l->gate,true),thread=std::exchange(l->thread,true);
        scheduled=false;nowNS+=delay;fn(target,this);
        l->gate=gate;l->thread=thread;
    }
};
static std::function<void()> sleepAction;
struct IOCommandGate:IOEventSource {
    OSObject *target;
    void *event=nullptr;
    bool waking=false;
    static IOCommandGate *commandGate(OSObject *o){auto p=new IOCommandGate;p->target=o;return p;}
    int runAction(IOWorkLoop::Action f,void *arg=nullptr){return m->wl?m->wl->runAction(f,target,arg):-1;}
    int commandSleep(void *p,uint64_t due,unsigned type){
        auto l=m->wl;
        assert(!held && l->inGate() && !l->onThread() && type==THREAD_ABORTSAFE);
        event=p;waking=false;l->gate=false;
        if(sleepAction)sleepAction();else lastTimer->tick();
        l->gate=true;event=nullptr;
        if(!waking)nowNS=due;
        return waking?THREAD_AWAKENED:THREAD_TIMED_OUT;
    }
    void commandWakeup(void *p,bool one){assert(one && m->wl->inGate() && p==event);waking=true;}
};
struct IOMemoryMap:OSObject {
    alignas(4096) uint32_t words[0x40000/4]{};
    uint64_t phys=0xa4600000,len=0x40000,offset=0;
    uint64_t getVirtualAddress(){return reinterpret_cast<uint64_t>(words)+offset;}
    uint64_t getPhysicalAddress(){return phys;}
    uint64_t getLength(){return len;}
};
struct IOPCIDevice:IOService {
    unsigned number=0,fn=0;
    std::map<unsigned,uint32_t> config;
    IOService *owner=nullptr;
    IOMemoryMap *bar=nullptr;
    unsigned mappings=0;
    std::vector<unsigned> writes;
    std::function<void(uint16_t)> onWrite;
    std::function<void(unsigned)> onRead080;
    void configWrite16(unsigned off,uint16_t value){
        if(off==0x90){
            assert(!held && !isInactive() && getPowerState()==2 && !getBusyState() && !fn && number<2);
            assert(config[0]==0x24231b21 && (config[off]^value)==0x10);
            assert(value==0xc00 || (value==0xc02 && getProperty("IOPCITunnelL1Enable")==kOSBooleanTrue));
            assert(config[0x92]==0x1011 && config[0x9a]==0 && !config[0x74]);
            writes.push_back(value);config[off]=value;
            if(onWrite)onWrite(value);
            return;
        }
        assert(off==4 && !held && owner && owner->getWorkLoop()->inGate() &&
               !isInactive() && (getPowerState()==2 || (getPowerState()==0 && getDesiredPowerState()==2 &&
               config[0x7c]==0 && config[0x78]==1 && (value==0x402 || value==0x406))) && config[6]==0x10 &&
               config[0]==0x24251b21 && config[0x68]==0x000f7811 && config[0x50]==0x00866805);
        assert((config[off]==0 && value==0x402) || (config[off]==0x402 && (value==0 || value==0x406)) ||
               (config[off]==0x406 && value==0x402));
        writes.push_back(value);
        config[off]=value;
        if(onWrite)onWrite(value);
    }
    unsigned reads=0;
    uint32_t configRead32(unsigned k){assert(!held);++reads;if(onRead080)onRead080(k);return config[k];}
    uint16_t configRead16(unsigned k){return configRead32(k);}
    uint8_t configRead8(unsigned k){return configRead32(k);}
    bool isOpen(const IOService *s=nullptr){return s?owner==s:owner!=nullptr;}
    bool findPCICapability(int,UInt8 *v){*v=0x80;return true;}
    unsigned getDeviceNumber(){return number;}
    unsigned getFunctionNumber(){return fn;}
    IOMemoryMap *mapDeviceMemoryWithIndex(unsigned i){
        assert(!held && !i && owner && !config[4]);++mappings;if(bar)bar->retain();return bar;
    }
};
static int enableFailure=0;
static std::vector<unsigned long> requests,changes;
static std::function<void(unsigned long)> pmCallback;
static std::function<void()> duringRegister;
struct AppleThunderboltGenericHAL:IOService {
    unsigned char apple[0x1c8-0x88]{};
    virtual IOReturn registerPM(){return 0;}
    virtual IOReturn enable(){
        assert(!held && getWorkLoop()->inGate());auto rc=enablePowerManagement();
        if(!rc)put(0x130,uint8_t(1));return rc;
    }
    virtual IOReturn enablePowerManagement(){if(duringRegister)duringRegister();return enableFailure;}
    virtual IOReturn poweredStart(){std::abort();}
    virtual void forcePowerState(unsigned long n){assert(!held);requests.push_back(n);}
    virtual IOReturn setPowerState(unsigned long n,IOService *){
        assert(!held && getWorkLoop()->inGate());changes.push_back(n);
        m->power=n;put(0xf0,n);
        if(n==3)assert(poweredStart()==0);
        if(pmCallback)pmCallback(n);
        return 0;
    }
    virtual void earlyWake(){assert(!held);}
    virtual void lateSleep(){if(pmCallback)pmCallback(101);}
    virtual void systemWillShutdown(IOOptionBits){if(pmCallback)pmCallback(100);}
    virtual uint32_t registerRead32(unsigned){std::abort();}
    virtual uint16_t registerRead16(unsigned){std::abort();}
    virtual uint8_t registerRead8(unsigned){std::abort();}
    virtual void registerWrite32(unsigned,unsigned){std::abort();}
    virtual void registerWrite16(unsigned,unsigned short){std::abort();}
    virtual void registerWrite8(unsigned,unsigned char){std::abort();}
};
struct AppleThunderboltIntelPCIHAL:AppleThunderboltGenericHAL {
    IOReturn enablePowerManagement()override{
        auto rc=AppleThunderboltGenericHAL::enablePowerManagement();
        if(!rc)forcePowerState(0);return rc;
    }
};
struct AppleThunderboltHALType4:AppleThunderboltIntelPCIHAL {
    bool start(IOService *p)override{
        if(!IOService::start(p))return false;
        static_cast<IOPCIDevice *>(p)->owner=this;return true;
    }
};
static_assert(sizeof(AppleThunderboltHALType4)==0x1c8);
static std::function<void(void *,int,bool)> delivery;
static void pollTX(void *m,int i){assert(!held);delivery(m,i,false);}
static void pollRX(void *m,int i){assert(!held);delivery(m,i,true);}
static void pollOriginalIRQ(OSObject *){std::abort();}
#include "Board.hpp"
#include "PrepScope039.hpp"
#include "MockFirmware038.inc"
struct Trigger078 {
    void (*cb)(void *,void *);
    void *obj;
    bool wait048;
};
using thread_call_t=Trigger078 *;
static thread_call_t work078;
static thread_call_t work048;
static bool fail078;
static uint64_t pending048;
static uint64_t pending078;
static const int THREAD_CALL_PRIORITY_USER=2;
static thread_call_t thread_call_allocate_with_priority(void (*cb)(void *,void *),void *obj,int pri){
    assert(pri==2);
    bool wait=!strcmp(static_cast<OSObject *>(obj)->getMetaClass()->getClassName(),"ASM4242NativePrep");
    assert(wait?!work048:!work078);
    return fail078?nullptr:new Trigger078{cb,obj,wait};
}
static void thread_call_enter1_delayed(thread_call_t job,void *token,uint64_t due){
    auto &work=job->wait048?work048:work078;
    auto &pending=job->wait048?pending048:pending078;
    assert(job && token==job && (!work || (work==job && !pending)));
    assert(due==nowNS+30000ULL*kMillisecondScale || due==nowNS+2000ULL*kMillisecondScale);
    pending=due;
    work=job;
}
static void thread_call_free(thread_call_t job){
    auto &work=job->wait048?work048:work078;
    auto &pending=job->wait048?pending048:pending078;
    assert(job && (!work || work==job));delete job;work=nullptr;pending=0;
}
static void run078(){
    nowNS+=30000000000ULL;
    assert(work078 && pending078==nowNS);work078->cb(work078->obj,work078);assert(!work078);
}
static unsigned prepRecords=0;
static char prepRecord[160];
static void logPrep(const char *fmt,unsigned pass,unsigned port,const char *reason,unsigned requests){
    int n=snprintf(prepRecord,sizeof(prepRecord),fmt,pass,port,reason,requests);
    assert(n>0 && unsigned(n)<sizeof(prepRecord));
    ++prepRecords;
}
#undef IOLog
#define IOLog(...) logPrep(__VA_ARGS__)
#include "early038.inc"
#undef IOLog
#define IOLog(...) (++warnings)
static void tests080();
#include "assembled038.inc"
#include "Fabric036.hpp"
