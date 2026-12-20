// Cold placeholders are registry entries, not PCI nubs. They may have
// been replaced by a real IOPCIDevice and then removed on physical detach.
// The original empty entry (if still present) must retain its original ID.
// An empty list is meaningful only under the original, still-live U4UP.
// Never interpret a null iterator as an empty list or reuse a borrowed ID.
constexpr char treeKey073[]="ASM040Placeholders";
struct Pair073 {
    U stub[2];
    bool valid(const Identity &id)const{
        if(!stub[0] || !stub[1] || stub[0]==stub[1])return false;
        for(U x:id.id)if(x==stub[0] || x==stub[1])return false;
        return true;
    }
    bool same(const Pair073 &b)const{return stub[0]==b.stub[0] && stub[1]==b.stub[1];}
    __attribute__((noinline)) bool load(IOService *client,const Identity &id){
        OSObject *raw=client->copyProperty(treeKey073);
        auto d=OSDynamicCast(OSData,raw);
        const void *bytes=d && d->getLength()==sizeof(*this)?d->getBytesNoCopy():nullptr;
        const bool ok=bytes!=nullptr;
        if(ok)memcpy(stub,bytes,sizeof(stub));
        OSSafeReleaseNULL(raw);
        return ok && valid(id);
    }
};
static_assert(sizeof(Pair073)==16);
class Tree073 final {
    U parents[2]{};
    Pair073 pairs{};
    __attribute__((noinline)) static bool parent(IOPCIDevice *p,U &out){
        IORegistryEntry *ref=p->copyParentEntry(gIODTPlane);
        auto top=OSDynamicCast(IOPCIDevice,ref);
        bool valid=top && top!=p && !top->isInactive();
        if(valid)out=top->getRegistryEntryID();
        OSSafeReleaseNULL(ref);
        return valid && out;
    }
    __attribute__((noinline)) static bool child(IOPCIDevice *p,unsigned side,bool mayBeGone,U &out){
        if(mayBeGone){
            OSIterator *it=p->getChildIterator(gIODTPlane);
            if(!it)return false;
            const bool none=!it->getNextObject();
            const bool ok=it->isValid();
            it->release();
            if(!ok)return false;
            if(none){
                IORegistryEntry *first=p->copyChildEntry(gIODTPlane);
                if(first){first->release();return false;}
                out=0;return true;
            }
        }
        return Vacancy070::placeholder(p,side,out);
    }
public:
    __attribute__((noinline)) bool read(IOPCIDevice *p,unsigned side,bool mayBeGone){
        if(!p || side>=2 || parents[side] || !gIODTPlane || p->isInactive())return false;
        U first=0,last=0;
        if(!parent(p,parents[side]) || !child(p,side,mayBeGone,first) ||
           !child(p,side,mayBeGone,pairs.stub[side]) || first!=pairs.stub[side] ||
           !parent(p,last) || last!=parents[side] || p->isInactive())return false;
        return true;
    }
    bool attached047(IOPCIDevice *p,unsigned side,U pci){
        if(!gIODTPlane)return false;
        return p && side<2 && !parents[side] && pci && !p->isInactive() &&
               parent(p,parents[side]) && (pairs.stub[side]=pci)!=0;
    }
    __attribute__((noinline)) bool attached048(IOPCIDevice *p,unsigned side,U pci){
        if(!gIODTPlane || !p || side>=2 || parents[side] || !pci || p->isInactive() ||
           p->getProperty("IOPCIOnline")!=kOSBooleanTrue || p->getProperty("IOPCITunnelBootDefer") ||
           !parent(p,parents[side]))return false;
        IORegistryEntry *raw=p->copyChildEntry(gIODTPlane);
        auto leaf=OSDynamicCast(IOPCIDevice,raw);
        IORegistryEntry *up=leaf?leaf->copyParentEntry(gIODTPlane):nullptr;
        OSIterator *it=p->getChildIterator(gIODTPlane);
        bool ok=leaf && leaf->getRegistryEntryID()==pci && leaf->getProperty("IOPCITunnelled")==kOSBooleanTrue &&
            !leaf->getProperty("Terminate Reason") && up==p && it && it->getNextObject()==leaf &&
            !it->getNextObject() && it->isValid() && parent(p,parents[side]);
        OSSafeReleaseNULL(it);OSSafeReleaseNULL(up);OSSafeReleaseNULL(raw);
        if(ok)pairs.stub[side]=pci;
        return ok && pairs.stub[side]==pci && !p->isInactive();
    }
    bool initial(const Identity &host,const Pair073 &published)const{
        return published.valid(host) && pairs.same(published) &&
            parents[0]==host.id[3] && parents[1]==host.id[3];
    }
    bool vanished(unsigned slot)const{
        return (slot==1 || slot==2) && !pairs.stub[slot-1];
    }
    bool gone048(IOPCIDevice *p,unsigned side,U parentID){
        return parentID && read(p,side,true) && parents[side]==parentID && vanished(side+1);
    }
    bool later078(const Pair073 &published,U parentID,unsigned mask,unsigned online=0,U pci=0,
                  const Witness048 *attached=nullptr,unsigned retired=0)const{
        if(!parentID || parents[0]!=parentID || parents[1]!=parentID || mask>3)return false;
        if(retired & ~(attached?attached->mask:0U))return false;
        if(online>2 || bool(online)!=bool(pci))return false;
        for(unsigned i=0;i<2;++i){
            if(online==i+1){
                if(!(mask&(1u<<i)) || pairs.stub[i]!=pci || pci==published.stub[0] || pci==published.stub[1])return false;
            }else if(attached && (attached->mask & ~retired & (1u<<i))){
                if(!(mask&(1u<<i)) || pairs.stub[i]!=attached->children[i] ||
                   attached->children[i]!=published.stub[i] || attached->children[i]==published.stub[1-i])return false;
            }else if(pairs.stub[i]!=published.stub[i] && (!(mask&(1u<<i)) || pairs.stub[i]))return false;
        }
        return true;
    }
    bool later(const Pair073 &published,U parentID,unsigned mayBeGone)const{
        if(!parentID || parents[0]!=parentID || parents[1]!=parentID || mayBeGone>2)return false;
        for(unsigned i=0;i<2;++i)
            if(pairs.stub[i]!=published.stub[i] && (mayBeGone!=i+1 || pairs.stub[i]))return false;
        return true;
    }
};
