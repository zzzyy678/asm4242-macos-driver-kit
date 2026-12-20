// A cached presence flag survives physical removal on this board. Only a
// witnessed tunnel loss can use this branch. Never update cached properties.
struct Witness048 {
    Stamp host{};
    U children[2]{},bridges[2]{},emptyBridges[2]{};
    uint32_t vendor[2]{},device[2]{},classCode[2]{},revision[2]{},link[2]{},slot[2]{};
    unsigned mask=0;
    bool complete()const{
        if(!mask || mask>3)return false;
        U all[18]{};unsigned n=0;
        for(unsigned i=0;i<14;++i){
            if(Budget036::used(slots[i])!=bool(host.values[i]))return false;
            if(host.values[i])all[n++]=host.values[i];
        }
        for(unsigned i=0;i<2;++i){
            if(!children[i] || !bridges[i] || !emptyBridges[i] || bridges[i]!=emptyBridges[i])return false;
            if(mask&(1u<<i)){
                if(!vendor[i] || vendor[i]>0xffff || vendor[i]==0xffff ||
                   device[i]>0xffff || !classCode[i] || classCode[i]>0xffffff ||
                   revision[i]>0xff || !(link[i]&0x2000U) || !(link[i]&0x000fU) ||
                   !(slot[i]&0x0040U))return false;
            }else if(vendor[i] || device[i] || classCode[i] || revision[i] || link[i] || slot[i])return false;
            all[n++]=children[i];all[n++]=bridges[i];
        }
        for(unsigned i=0;i<n;++i)for(unsigned j=0;j<i;++j)if(all[i]==all[j])return false;
        return n==18-2*firstBridge;
    }
    bool same(const Witness048 &b)const{
        if(mask!=b.mask || !host.same(b.host))return false;
        for(unsigned i=0;i<2;++i)
            if(children[i]!=b.children[i] || bridges[i]!=b.bridges[i] ||
               emptyBridges[i]!=b.emptyBridges[i] || vendor[i]!=b.vendor[i] ||
               device[i]!=b.device[i] || classCode[i]!=b.classCode[i] ||
               revision[i]!=b.revision[i] || link[i]!=b.link[i] || slot[i]!=b.slot[i])return false;
        return true;
    }
};
static_assert(sizeof(Witness048)==216);
static bool dataValue048(IORegistryEntry *entry,const char *property,uint32_t &value){
    OSObject *raw=entry?entry->copyProperty(property):nullptr;
    auto data=OSDynamicCast(OSData,raw);
    const void *bytes=data && data->getLength()==4?data->getBytesNoCopy():nullptr;
    if(bytes)memcpy(&value,bytes,sizeof(value));
    OSSafeReleaseNULL(raw);
    return bytes!=nullptr;
}
static void copyWitness048(Witness048 &out,const void *raw){
    auto *destination=reinterpret_cast<uint8_t *>(&out);
    auto *source=static_cast<const uint8_t *>(raw);
    for(unsigned i=0;i<sizeof(out);++i)destination[i]=source[i];
}
static bool endpoint048(IOPCIDevice *node,uint32_t *signature){
    if(!node || node->isInactive() || node->getProperty("IOPCITunnelled")!=kOSBooleanTrue ||
       node->getProperty("Terminate Reason"))return false;
    const char *keys[]={"vendor-id","device-id","class-code","revision-id"};
    uint32_t values[4]{};
    for(unsigned i=0;i<4;++i)if(!dataValue048(node,keys[i],values[i]))return false;
    if(!values[0] || values[0]>0xffff || values[0]==0xffff || values[1]>0xffff ||
       !values[2] || values[2]>0xffffff || values[3]>0xff)return false;
    if(signature)memcpy(signature,values,sizeof(values));
    return !node->isInactive();
}
// Direct link property lookups may issue PCI reads on this kernel.
static bool activeStatus048(IOService *port,uint32_t &link,uint32_t &slot){
    OSDictionary *table=port?port->dictionaryWithProperties():nullptr;
    if(!table)return false;
    auto l=OSDynamicCast(OSNumber,table->getObject("IOPCIExpressLinkStatus"));
    auto s=OSDynamicCast(OSNumber,table->getObject("IOPCIExpressSlotStatus"));
    const bool ok=l && s && l->unsigned64BitValue()<0xffff && s->unsigned64BitValue()<0xffff &&
        table->getObject("IOPCIOnline")==kOSBooleanTrue &&
        !table->getObject("IOPCITunnelBootDefer") && !table->getObject("Terminate Reason");
    if(ok){link=uint32_t(l->unsigned64BitValue());slot=uint32_t(s->unsigned64BitValue());}
    table->release();
    return ok && (link&0x2000U) && (link&0x000fU) && (slot&0x0040U);
}
template<class Plane> static bool noChildren048(IORegistryEntry *p,Plane plane){
    OSIterator *it=p->getChildIterator(plane);
    if(!it)return false;
    bool ok=!it->getNextObject() && it->isValid();
    it->release();
    return ok;
}
static bool vacantBridge048(IOPCIDevice *pci,U &id){
    OSIterator *it=pci->getChildIterator(gIOServicePlane);
    if(!it)return false;
    auto b=OSDynamicCast(IOService,it->getNextObject());
    if(!b){it->release();return false;}
    bool ok=!b->isInactive();
    {
        ok=ok && !b->isInactive() && b->getProvider()==pci &&
            !strcmp(b->getMetaClass()->getClassName(),"IOPCI2PCIBridge") &&
            !b->getBusyState() && b->getPowerState()==2 &&
            noChildren048(b,gIOServicePlane) && b->getRegistryEntryID();
        if(ok)id=b->getRegistryEntryID();
        ok=ok && !it->getNextObject() && it->isValid();
    }
    it->release();
    return ok;
}
static bool bridgeOnly048(IOPCIDevice *pci, U &id, U childID=0,uint32_t *signature=nullptr){
    OSIterator *it=pci->getChildIterator(gIOServicePlane);
    if(!it)return false;
    auto b=OSDynamicCast(IOService,it->getNextObject());
    bool ok=b && !b->isInactive() && b->getProvider()==pci &&
        !strcmp(b->getMetaClass()->getClassName(),"IOPCI2PCIBridge") &&
        b->getPowerState()==2 && !b->getBusyState() && b->getRegistryEntryID();
    if(ok){
        id=b->getRegistryEntryID();
        if(!childID)ok=noChildren048(b,gIOServicePlane);
        else {
            OSIterator *children=b->getChildIterator(gIOServicePlane);
            auto c=children?OSDynamicCast(IOPCIDevice,children->getNextObject()):nullptr;
            ok=c && !c->isInactive() && c->getProvider()==b && c->getRegistryEntryID()==childID &&
                endpoint048(c,signature) &&
                !children->getNextObject() && children->isValid();
            OSSafeReleaseNULL(children);
        }
        ok=ok && b->getProvider()==pci && !b->isInactive() && !it->getNextObject() && it->isValid();
    }
    it->release();
    return ok;
}
// ASPM L1 (bit 1) can survive an attached restart. It is independent of
// Link Disable (bit 4). Match only the two known policies on this bridge.
// Never infer support from the control word or enable L1 ourselves.
constexpr unsigned disable048=0x10, l1Only048=0x2;
static bool linkControl048(IOPCIDevice *p,unsigned side,unsigned ctl,bool runtime){
    const unsigned enabled=ctl & ~disable048;
    return enabled==0xc00 ||
        (runtime && enabled==(0xc00|l1Only048) && p && side<2 &&
         (board053[4+side].link & (1u<<11)) &&
         p->getProperty("IOPCITunnelL1Enable")==kOSBooleanTrue);
}
struct Live048 {
    unsigned port=0,control=0,link=0,slot=0,pm=0;
    bool same(const Live048 &b)const{
        return port==b.port && control==b.control && link==b.link && slot==b.slot && pm==b.pm;
    }
};
__attribute__((noinline)) static bool empty048(IOPCIDevice *p,unsigned side,bool beforeApple,Live048 *out=nullptr,
        U *bridgeID=nullptr,bool runtime=false){
    if(!p || side>1 || !gIODTPlane || p->isInactive() || p->getBusyState() ||
       p->getPowerState()!=2 || p->getDeviceNumber()!=side || p->getFunctionNumber() ||
       !check053(p,4+side,true))return false;
    auto clear=[&](U &id){
        OSDictionary *d=p->dictionaryWithProperties();
        if(!d)return false;
        auto s=OSDynamicCast(OSNumber,d->getObject("IOPCIExpressSlotStatus"));
        auto l=OSDynamicCast(OSNumber,d->getObject("IOPCIExpressLinkStatus"));
        bool ok=s && l && ((!s->unsigned64BitValue() && l->unsigned64BitValue()==0x1011) ||
                (s->unsigned64BitValue()==0x40 && l->unsigned64BitValue()==0x3011)) &&
            d->getObject("IOPCIConfigured")==kOSBooleanTrue && d->getObject("IOPCIResourced")==kOSBooleanTrue &&
            d->getObject("IOPCITunnelLinkChange")==kOSBooleanTrue &&
            !d->getObject("IOPCIOnline") && !d->getObject("IOPCITunnelBootDefer") &&
            !d->getObject("assigned-addresses") && !d->getObject("Terminate Reason") &&
            (!beforeApple || (!d->getObject("Thunderbolt Entry ID") && !d->getObject("Thunderbolt Path")));
        d->release();
        U bridge=0;
        bool graph=vacantBridge048(p,bridge);
        id=bridge;
        return ok && !p->isInactive() && p->getPowerState()==2 && !p->getBusyState() &&
            noChildren048(p,gIODTPlane) && graph && !p->isInactive();
    };
    U a=0,b=0;
    if(!clear(a))return false;
    UInt8 cap=0;
    if(p->configRead32(0)!=0x24231b21 || p->configRead32(8)>>8!=0x060400 ||
       !p->findPCICapability(kIOPCIPCIExpressCapability,&cap) || cap!=0x80 ||
       p->configRead8(0x70)!=1 || p->configRead8(0x80)!=16 || p->configRead16(0x82)!=0x162 ||
       p->configRead32(0x8c)!=board053[4+side].link || p->configRead32(0x94)!=0x40060)return false;
    auto ctl=p->configRead16(0x90);
    if(out)*out={side+1,ctl,0xffff,0xffff,0xffff};
    auto controlOK=[&](){return linkControl048(p,side,ctl,runtime && !beforeApple);};
    auto live=[&](){
        if(p->isInactive() || p->getBusyState() || p->getPowerState()!=2 ||
           p->configRead16(0x90)!=ctl)return false;
        Live048 row{side+1,ctl,p->configRead16(0x92),p->configRead16(0x9a),p->configRead16(0x74)};
        if(out)*out=row;
        return controlOK() && !(row.pm&0x8003) && row.link==0x1011 && !row.slot &&
            !p->isInactive() && !p->getBusyState() && p->getPowerState()==2;
    };
    bool stable=controlOK() && live() && clear(b) && a==b && live();
    if(stable && bridgeID)*bridgeID=a;
    return stable;
}
