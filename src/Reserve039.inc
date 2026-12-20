// Included in Poll029. Registry walks, plus read-only PCI checks for
// confirmed departures. No writes, rescans, power changes or stored pointers.
class Reservation {
    using Why=Budget036::Why;
    using Identity=Budget036::Identity;
    using Word=Budget036::Word;
    // All operations are serialized on the existing controller gate.
    class Cursor {
        IOService *held[12];
        unsigned depth=0;
    public:
        explicit Cursor(IOService *s){if(s){s->retain();held[depth++]=s;}}
        ~Cursor(){while(depth)held[--depth]->release();}
        Cursor(const Cursor &)=delete;
        Cursor &operator=(const Cursor &)=delete;
        IOService *up(){
            if(!depth || depth==12)return nullptr;
            auto p=held[depth-1];
            if(!p || p->isInactive())return nullptr;
            IORegistryEntry *parent=p->copyParentEntry(gIOServicePlane);
            auto next=OSDynamicCast(IOService,parent);
            if(!next || p->getProvider()!=next || next->isInactive() || p->isInactive()){
                OSSafeReleaseNULL(parent);
                return nullptr;
            }
            held[depth++]=next;
            return next;
        }
    };
    class Children {
        OSIterator *it;
    public:
        explicit Children(IOService *p):it(p?p->getChildIterator(gIOServicePlane):nullptr){}
        Children(const Children &)=delete;
        Children &operator=(const Children &)=delete;
        ~Children(){OSSafeReleaseNULL(it);}
        OSObject *next(){return it?it->getNextObject():nullptr;}
        bool done(){return it && !next() && it->isValid();}
    };
    static bool bytes(IOService *p,const char *name,const void *b,unsigned n){
        OSObject *o=p->copyProperty(name);
        auto d=OSDynamicCast(OSData,o);
        bool ok=d && d->getLength()==n && d->isEqualTo(b,n);
        OSSafeReleaseNULL(o);
        return ok;
    }
    static bool role(IOService *p,unsigned h){
        OSObject *o=p->copyProperty("IOPCIHPType");
        auto n=OSDynamicCast(OSNumber,o);
        bool ok=h?(n && n->unsigned64BitValue()==h):!o;
        OSSafeReleaseNULL(o);
        return ok;
    }
    static bool hardware(IOPCIDevice *p,Word pci,Word type){
        const Word vendor=pci&0xffff,device=pci>>16;
        return bytes(p,"vendor-id",&vendor,4) && bytes(p,"device-id",&device,4) &&
            bytes(p,"class-code",&type,4) && p->getProperty("IOPCIResourced")==kOSBooleanTrue &&
            !p->getProperty("IOPCITunnelled") && !p->getProperty("IOPCITunnelID");
    }
    static Why bridge(unsigned i,IOPCIDevice *p,IOService *s,Identity &id){
        if(!p || !s || s->getProvider()!=p || s->isInactive() || p->isInactive() ||
           strcmp(s->getMetaClass()->getClassName(),"IOPCI2PCIBridge"))return Why::Missing;
        if(p->getBusyState() || s->getBusyState())return Why::Busy;
        if(p->getPowerState()!=2 || s->getPowerState()!=2)return Why::Power;
        if(!id.bind(i,p->getRegistryEntryID()) || !id.bind(i+8,s->getRegistryEntryID()))return Why::IdentityChanged;
        const auto &plan=Budget036::path[i];
        if(!Scope038::check053(p,i,true) || !hardware(p,plan.pci,0x060400) || p->getProperty("IOPCIConfigured")!=kOSBooleanTrue ||
           p->getProperty("assigned-addresses"))return Why::Hardware;
        if(!textIs(p,"pcidebug",plan.bdf) || p->getDeviceNumber()!=plan.dev ||
            p->getFunctionNumber()!=plan.fn)return Why::Address;
        const bool port=i==4 || i==5;
        if(!role(p,plan.hp) || p->getProperty("IOPCIHotPlug") || p->getProperty("IOPCILinkChange") ||
           p->getProperty("IOPCITunnelLinkChange")!=(port?kOSBooleanTrue:nullptr))return Why::Mode;
        if(!bytes(p,"ranges",plan.ranges,sizeof(plan.ranges)))return Why::Ranges;
        const uint8_t flag=1;
        if(p->getProperty("PCI-Thunderbolt") || (i==3?!bytes(p,Budget036::tag,&flag,1):
            p->getProperty(Budget036::tag)!=nullptr))return Why::Trigger;
        return p->isInactive() || s->isInactive()?Why::Missing:Why::OK;
    }
    static Why endpoint(unsigned i,IOPCIDevice *p,IOPCIDevice *nhi,Identity &id){
        using namespace Budget036;
        if(!p || p->isInactive() || p->getBusyState() || p->getDeviceNumber() || p->getFunctionNumber() ||
          !Scope038::check053(p,i+8,true) || !role(p,0) || p->getProperty("IOPCIHotPlug") ||
          p->getProperty("IOPCILinkChange") || p->getProperty("IOPCITunnelLinkChange") ||
          p->getProperty("ranges") || p->getProperty(tag) || p->getProperty("PCI-Thunderbolt") ||
          !id.bind(16+i,p->getRegistryEntryID()))return Why::Internal;
        const bool good=i?
            (p==nhi && textIs(p,"pcidebug",Board049::endpoints[1]) && hardware(p,0x24251b21,0x0c0340) &&
                bytes(p,"assigned-addresses",nhiBars,sizeof(nhiBars))):
            (p!=nhi && textIs(p,"pcidebug",Board049::endpoints[0]) && hardware(p,0x24261b21,0x0c0330) &&
                bytes(p,"assigned-addresses",usbBar,sizeof(usbBar)));
        return good && !p->isInactive()?Why::OK:Why::Internal;
    }
    static Why checkPorts(IOService *bus,IOPCIDevice *nhi,IOPCIDevice *down,IOService *pp,Identity &id,
                          Scope038::Tree073 *early,unsigned departed,const Scope038::Witness048 *attached){
        if(attached && !attached->complete())return Why::Link;
        Children entries(bus);
        unsigned seen=0;
        while(auto obj=entries.next()){
            auto p=OSDynamicCast(IOPCIDevice,obj);
            if(!p || p->isInactive() || p->getProvider()!=bus)return Why::Missing;
            unsigned j=p->getDeviceNumber();
            if(j>=4 || (seen&(1U<<j)))return Why::Child;
            seen|=1U<<j;
            Children children(p);
            auto s=OSDynamicCast(IOService,children.next());
            if(j==3 && (p!=down || s!=pp))return Why::Internal;
            Why reason=bridge(4+j,p,s,id);
            if(reason!=Why::OK)return reason;
            Children devices(s);
            if(j<2){
                const bool witnessed=attached && (attached->mask&(1u<<j));
                if(witnessed){
                    if(p->getProperty("IOPCIOnline")!=kOSBooleanTrue || p->getProperty("IOPCITunnelBootDefer") ||
                       p->getProperty("Terminate Reason") || !early || !early->attached048(p,j,attached->children[j]))return Why::Link;
                    auto leaf=OSDynamicCast(IOPCIDevice,devices.next());
                    if(!leaf || leaf->isInactive() || leaf->getProvider()!=s ||
                       leaf->getRegistryEntryID()!=attached->children[j] ||
                       leaf->getProperty("IOPCITunnelled")!=kOSBooleanTrue || leaf->getProperty("Terminate Reason"))return Why::Child;
                }else{
                    if(p->getProperty("IOPCIOnline") || p->getProperty("IOPCITunnelBootDefer"))return Why::Link;
                    if(early && (p->getProperty("Thunderbolt Entry ID") || p->getProperty("Thunderbolt Path") ||
                        p->getProperty("Terminate Reason") || !early->read(p,j,!departed || (departed&(1u<<j)))))return Why::Child;
                    if((departed&(1u<<j)) && (!early || !early->vanished(j+1) ||
                        !Scope038::empty048(p,j,true)))return Why::Link;
                }
            }else{
                auto leaf=OSDynamicCast(IOPCIDevice,devices.next());
                if(!leaf || leaf->getProvider()!=s)return Why::Internal;
                reason=endpoint(j-2,leaf,nhi,id);
                if(reason!=Why::OK)return reason;
            }
            if(!devices.done() || !children.done() || s->isInactive() || p->isInactive())return Why::Child;
        }
        return seen==15 && entries.done() && !bus->isInactive()?Why::OK:Why::Incomplete;
    }
    static Why measure(IOPCIDevice *p,Identity &id,Scope038::Tree073 *early=nullptr,unsigned departed=0,
                       const Scope038::Witness048 *attached=nullptr){
        Cursor cursor(p);
        auto pp=cursor.up();
        auto down=OSDynamicCast(IOPCIDevice,cursor.up());
        auto bus=cursor.up();
        if(!pp || !down || !bus || !p || p->isInactive())return Why::Missing;
        Why reason=checkPorts(bus,p,down,pp,id,early,departed,attached);
        if(reason!=Why::OK)return reason;
        for(unsigned n=4;n>Budget036::firstBridge;--n){
            auto parent=OSDynamicCast(IOPCIDevice,cursor.up());
            reason=bridge(n-1,parent,bus,id);
            if(reason!=Why::OK)return reason;
            if(n>Budget036::firstBridge+1)bus=cursor.up();
        }
        return id.complete()?Why::OK:Why::Incomplete;
    }
    // The 18-entry host identity is needed before the preparation receipt
    // can be verified. The first walk records absence only. A missing DT
    // entry never suffices to authorize reading a bridge's configuration.
    static bool agrees048(const Scope038::Tree073 &tree,const Identity &id,
                          const Scope038::Pair073 &original,unsigned departed){
        if(!departed)return tree.initial(id,original);
        return original.valid(id) && tree.later078(original,id.id[3],departed) &&
            tree.vanished(1)==bool(departed&1) && tree.vanished(2)==bool(departed&2);
    }
    __attribute__((noinline)) static bool confirm048(IOPCIDevice *p,const Identity &id,
            const Scope038::Pair073 &original,unsigned departed){
        Identity next{};
        Scope038::Tree073 tree{};
        Scope038::Pair073 again{};
        unsigned mask=0;
        return measure(p,next,&tree,departed)==Why::OK && next.same(id) &&
            agrees048(tree,next,original,departed) && Scope038::Scope::matched(p,next,again,&mask) &&
            mask==departed && original.same(again);
    }
    __attribute__((noinline)) static bool confirmAttached048(IOPCIDevice *p,const Identity &id,
            const Scope038::Pair073 &original,const Scope038::Witness048 &attached){
        Identity next{};Scope038::Tree073 tree{};Scope038::Pair073 again{};Scope038::Witness048 observed{};
        return attached.complete() && measure(p,next,&tree,0,&attached)==Why::OK && next.same(id) &&
            tree.initial(next,original) && Scope038::Scope::matched(p,next,again,nullptr,&observed) &&
            original.same(again) && attached.same(observed);
    }
    Identity pinned{};
    Scope038::Pair073 cold073{};
    Scope038::Witness048 attached073{};
    unsigned removed048=0;
    // Only a probe on the recorded boot route can publish this identity.
    // A reader sees immutable data after the release store. No retained pointers.
    PeerOffer060::Peer bootPeer[2]{};
    unsigned publication[2]{};
    bool latched=false;
    Why latest=Why::Unchecked;
    unsigned count=0,passes=0;
public:
    // Published once before the host can be selected. Only pinned IDs
    // are read outside the gate. Parent matching can make the controller
    // busy, so the probe rechecks the preparation walk and both external
    // buses, while gated arming also requires every bridge to be idle.
    __attribute__((noinline)) bool still061(IOPCIDevice *p,bool before,Scope038::Pair073 &original,
            unsigned online=0,unsigned retired=0)const{
        if((before && (online || retired)) || (retired & ~attached073.mask))return false;
        unsigned mask=0;
        Scope038::Witness048 attached{};
        if(!latched || !p || !Scope038::Scope::matched(p,pinned,original,&mask,&attached) ||
           (attached073.mask && !attached073.same(attached)) || (!attached073.mask && attached.mask) ||
           mask!=removed048 || !cold073.same(original))return false;
        if(!before){
            // external() validates each live child and both Apple associations.
            // A matched HAL owns the NHI and the other socket may now be in use.
            return Scope038::Scope::unchanged061(p,pinned,online,attached073.mask?&attached073:nullptr,retired);
        }
        Identity sample{};
        if(attached073.mask){
            Scope038::Tree073 tree{};
            return measure(p,sample,&tree,removed048,&attached073)==Why::OK &&
                sample.same(pinned) && agrees048(tree,sample,cold073,removed048);
        }
        return measure(p,sample)==Why::OK && sample.same(pinned);
    }
    unsigned departed048()const{return latched?removed048:0;}
    unsigned samples()const{return count;}
    unsigned accepted()const{return passes;}
    unsigned reason()const{return unsigned(latest);}
    uint64_t identity(unsigned i)const{return latched && i<18?pinned.id[i]:0;}
    __attribute__((noinline)) bool validate(IOPCIDevice *p){
        Identity candidate{};
        ++count;
        Scope038::Tree073 early{};
        Scope038::Pair073 original{};
        Scope038::Witness048 attached{};
        if(!Scope038::Scope::attachedWitness(p,attached)){latest=Why::Generation;return false;}
        latest=measure(p,candidate,&early,0,attached.mask?&attached:nullptr);
        if(latest!=Why::OK)return false;
        unsigned mask=0;
        if((latched && !pinned.same(candidate)) || !Scope038::Scope::matched(p,candidate,original,&mask,&attached) ||
           !agrees048(early,candidate,original,mask) ||
           (latched && (!cold073.same(original) || mask!=removed048 ||
             bool(attached.mask)!=bool(attached073.mask) || (attached.mask && !attached073.same(attached)))) ||
           (mask && !confirm048(p,candidate,original,mask)) ||
           (attached.mask && !confirmAttached048(p,candidate,original,attached))){
            latest=Why::Generation;return false;
        }
        if(!latched){pinned=candidate;cold073=original;removed048=mask;
            memcpy(&attached073,&attached,sizeof(attached073));latched=true;}
        ++passes;
        return true;
    }
    bool publishBoot(unsigned i,const PeerOffer060::Peer &peer){
        if(i>=2 || !(attachedMask()&(1u<<i)) || peer.route!=2*i+1 || !peer.router || !peer.port)return false;
        unsigned none=0;
        if(!__atomic_compare_exchange_n(&publication[i],&none,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return false;
        bootPeer[i]=peer;
        __atomic_store_n(&publication[i],2,__ATOMIC_RELEASE);
        return true;
    }
    const PeerOffer060::Peer *peerAtBoot(unsigned i)const{
        if(i>=2 || __atomic_load_n(&publication[i],__ATOMIC_ACQUIRE)!=2)return nullptr;
        return &bootPeer[i];
    }
    unsigned attachedMask()const{return latched?attached073.mask:0;}
    bool attachedSnapshot(Scope038::Witness048 &out)const{
        if(!latched || !attached073.complete())return false;
        memcpy(&out,&attached073,sizeof(out));
        return true;
    }
    __attribute__((noinline)) bool attachedMatches(IOPCIDevice *p,IOService *ownerHAL=nullptr)const{
        if(!latched)return false;
        if(!attached073.mask)return true;
        Scope038::Witness048 current{};
        return Scope038::Scope::capture048(p,attached073.mask,current,ownerHAL) && attached073.same(current);
    }
};
