    // Only the delayed work item mutates these observations. No borrowed
    // provider or device pointer is retained between invocations.
    Scope038::Witness048 prior048{};
    unsigned port048=0,polls048=0,vacant048=0,unknown048=0,open048=0,ticks048=0,arrival048=0;
    bool confirmed048=false,attachedOffered048=false;
    unsigned observeJobActive048=0;
    enum { Idle048, Working048, Stopped048 };
    unsigned lifecycle048=Idle048;
    bool allowed048(IOPCIDevice *p){
        return p && !p->isInactive() && !isInactive() && getProvider()==p &&
            __atomic_load_n(&lifecycle048,__ATOMIC_ACQUIRE)!=Stopped048;
    }
    bool profile048(){
        OSObject *raw=copyProperty("ASMNativeProfile");
        auto profile=OSDynamicCast(OSString,raw);
        bool ok=profile && profile->isEqualTo("poll040") &&
            getProperty("ASMNativeHandoff")==kOSBooleanTrue;
        OSSafeReleaseNULL(raw);
        return ok;
    }
    void state048(const char *label){setProperty("ASM048WaitState",label);}
    void field048(const char *name,unsigned value){setProperty(name,uint64_t(value),32);}
    void record048(const Scope038::Live048 &v){
        if(!v.port)return;
        field048("ASM048LivePort",v.port);field048("ASM048Control",v.control);
        field048("ASM048Link",v.link);field048("ASM048Slot",v.slot);field048("ASM048PM",v.pm);
    }
    void clear048(IOService *owner){
        if(!publishedFlags)return;
        if(owner->getProperty("TBTFlags")==publishedFlags){
            if(owner->getProperty("ASMNativeReady")==kOSBooleanTrue)
                owner->removeProperty("ASMNativeReady");
            owner->removeProperty("TBTFlags");
        }
        OSSafeReleaseNULL(publishedFlags);
    }
    __attribute__((noinline)) bool poll048(IOPCIDevice *p){
        using S=Scope038::Scope;
        if(!p || !allowed048(p)){if(!isInactive())state048("provider-unavailable");return false;}
        field048("ASM048Ticks",++ticks048);
        if(!profile048()){state048("profile-unavailable");return false;}
        if(attachedOffered048){
            auto status=S::observe048(p,prior048);
            if(status==S::Replaced){state048("attached-replaced");return false;}
            if(status==S::Present){
                if(vacant048){vacant048=0;field048("ASM048EmptySamples",0);}
                unknown048=0;state048("attached-monitoring");return true;
            }
            if(status==S::Unknown){
                if(vacant048){vacant048=0;field048("ASM048EmptySamples",0);}
                if(++unknown048>=90){state048("attached-monitor-timeout");return false;}
                state048("attached-monitor-unknown");return true;
            }
            if(p->isOpen()){
                // Live matching owns this transition. Do not wait for a
                // shutdown-time close and then rewrite its startup receipt.
                state048("attached-gone-open");return false;
            }
            if(++unknown048>90){state048("attached-departure-refused");return false;}
            field048("ASM048EmptySamples",++vacant048);
            if(vacant048<3){state048("attached-gone-checking");return true;}
            state048("attached-departure-validation");
            if(recordAttachedDeparture048(p,prior048))return false;
            vacant048=0;field048("ASM048EmptySamples",0);
            state048("attached-departure-not-ready");return true;
        }
        if(p->isOpen()){
            field048("ASM048ProviderOpen",1);
            state048("waiting-provider-close");
            if(++open048>=90){state048("provider-open-timeout");return false;}
            return true;
        }
        field048("ASM048ProviderOpen",0);open048=0;
        const bool coldObserver=confirmed048 && !attachedOffered048 && !prior048.mask;
        if(p->getProperty("ASMNativeReady") && !coldObserver){state048("already-ready");return false;}
        if(p->getProperty("TBTFlags") && !coldObserver){state048("already-flagged");return false;}
        if(p->getProperty("Stage2_CM_Mode")){state048("legacy-mode");return false;}
        if(!confirmed048){
            if(++polls048>90){state048("unverified");return false;}
            Scope038::Witness048 w{};
            if(!S::capture048(p,1u<<(port048-1),w)){
                memset(&w,0,sizeof(w));
                if(!S::capture048(p,3,w)){
                    if(prior048.mask){state048("attached-changed");return false;}
                    return true;
                }
            }
            if(!prior048.mask){memcpy(&prior048,&w,sizeof(prior048));return true;}
            if(!prior048.same(w)){state048("changed");return false;}
            confirmed048=true;
            field048("ASM048WaitMask",w.mask);
            state048("attached");
            return true;
        }
        arrival048=0;
        auto status=S::track048(p,prior048,&arrival048);
        if(status==S::Arrived){
            const unsigned mask=prior048.mask|arrival048;
            Scope038::Witness048 arrived{};
            if(!S::capture048(p,mask,arrived) || !arrived.complete() ||
               (prior048.mask && !prior048.same(arrived))){
                state048("arrival-unverified");
                if(++unknown048>=90)return false;
                return true;
            }
            if(!prepareAttached048(p,arrived)){
                state048("arrival-refused");
                return false;
            }
            prior048=arrived;attachedOffered048=true;arrival048=0;unknown048=0;
            state048("attached-monitoring");
            return true;
        }
        if(status==S::Replaced || (vacant048 && status==S::Present)){
            state048("changed");return false;
        }
        if(status==S::Present){
            Scope038::Witness048 current{};
            if(!S::capture048(p,prior048.mask,current)){
                state048("rechecking attached device");
                if(++unknown048>=90){state048("timeout");return false;}
                return true;
            }
            if(!prior048.same(current)){state048("attached-changed");return false;}
            bool ok=prepareAttached048(p,prior048);
            if(ok){attachedOffered048=true;state048("attached-monitoring");return true;}
            state048("refused");return false;
        }
        if(status==S::Gone){
            S scope;
            scope.after048(prior048);
            bool complete=scope.check(p);
            record048(scope.last048());
            if(complete && allowed048(p)){
                unknown048=0;
                field048("ASM048EmptySamples",++vacant048);
                state048("checking");
                if(vacant048<3)return true;
                state048("handoff");
                bool ok=prepare048(p,true);
                state048(ok?"offered":"refused");
                return false;
            }
            setProperty("ASM048Blocked",scope.rejection());
        }
        if(vacant048){vacant048=0;field048("ASM048EmptySamples",0);}
        state048("waiting for vacancy");
        if(++unknown048>=90){state048("timeout");return false;}
        return true;
    }
    static void queue048(thread_call_t job){
        AbsoluteTime due;
        clock_interval_to_deadline(2000,kMillisecondScale,&due);
        thread_call_enter1_delayed(job,job,due);
    }
    static void tick048(void *owner,void *token){
        auto s=static_cast<ASM4242NativePrep *>(owner);
        auto job=static_cast<thread_call_t>(token);
        unsigned idle=Idle048;
        if(__atomic_compare_exchange_n(&s->lifecycle048,&idle,Working048,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
            IORegistryEntry *held=s->copyParentEntry(gIOServicePlane);
            auto pci=OSDynamicCast(IOPCIDevice,held);
            bool again=s->poll048(pci) && s->allowed048(pci);
            unsigned working=Working048;
            if(!__atomic_compare_exchange_n(&s->lifecycle048,&working,Idle048,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
                // stop ran while we held the provider. We own flag cleanup.
                if(pci)s->clear048(pci);
                again=false;
            }
            OSSafeReleaseNULL(held);
            if(again){queue048(job);return;}
        }
        IORegistryEntry *held=s->copyParentEntry(gIOServicePlane);
        auto pci=OSDynamicCast(IOPCIDevice,held);
        if(pci && pci->getProperty("ASM048ObserverActive")==kOSBooleanTrue)
            pci->removeProperty("ASM048ObserverActive");
        OSSafeReleaseNULL(held);
        thread_call_free(job);
        __atomic_store_n(&s->observeJobActive048,0,__ATOMIC_RELEASE);
        s->release();
    }
    bool observe048(IOPCIDevice *pci,unsigned port){
        if(port>2 || !allowed048(pci) || !profile048() || pci->isOpen() ||
           __atomic_load_n(&lifecycle048,__ATOMIC_ACQUIRE)!=Idle048 ||
           (pci->getProperty("ASMNativeReady") && !publishedFlags) ||
           (pci->getProperty("TBTFlags") && !publishedFlags) ||
           pci->getProperty("Stage2_CM_Mode"))return false;
        unsigned idle=0;
        if(!__atomic_compare_exchange_n(&observeJobActive048,&idle,1,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return false;
        if(pci->getProperty("ASM048ObserverActive") ||
           !pci->setProperty("ASM048ObserverActive",kOSBooleanTrue)){
            __atomic_store_n(&observeJobActive048,0,__ATOMIC_RELEASE);return false;
        }
        auto job=thread_call_allocate_with_priority(tick048,this,THREAD_CALL_PRIORITY_USER);
        if(!job){pci->removeProperty("ASM048ObserverActive");__atomic_store_n(&observeJobActive048,0,__ATOMIC_RELEASE);return false;}
        if(!IOService::start(pci)){thread_call_free(job);pci->removeProperty("ASM048ObserverActive");__atomic_store_n(&observeJobActive048,0,__ATOMIC_RELEASE);return false;}
        port048=port;
        field048("ASM048WaitPort",port);field048("ASM048Requests",0);
        state048("observing");
        retain();
        queue048(job);
        return true;
    }
    bool armEmpty048(IOPCIDevice *pci){
        if(!pci || !allowed048(pci) || pci->isOpen())return false;
        Scope038::Witness048 empty{};
        if(!Scope038::Scope::capture048(pci,0,empty))return false;
        prior048=empty;confirmed048=true;arrival048=0;polls048=0;
        return observe048(pci,0);
    }
