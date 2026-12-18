    // The control service retains identity on the shared loop and clears it
    // before releasing that reference. No follow-up of either manager.
    PCI030::Picture origin{};
    Trace035::Trace trace{};
    using Event=Trace035::Event;
    using Gate=Trace035::Gate;
    __attribute__((noinline)) void event(Event where,const PCI030::Picture *sample=nullptr){
        if(!session.valid() || !getWorkLoop() || !getWorkLoop()->inGate() ||
           trace.publishing || trace.count>=Trace035::Trace::limit)return;
        auto p=provider();
        if(!p || p->isInactive() || reinterpret_cast<Id>(p)!=origin.owner)return;
        auto a=trace.next(where,Poll029::ns());
        if(!a)return;
        a[4]=unsigned(power.phase)|(unsigned(power.fault)<<8)|(power.pmCalls<<16);
        a[5]=power.lastState;
        a[6]=unsigned(power.pmAttempt)|(unsigned(power.initialOff)<<1)|
             (unsigned(power.wakeSent)<<2)|(unsigned(power.entered)<<3)|
             (unsigned(queued)<<4)|(unsigned(tied(identity))<<5)|
             (unsigned(p->isOpen(this))<<6)|(unsigned(mapping!=nullptr)<<7)|
             (unsigned(Q::field<uint8_t,0x130,H>(this))<<8)|
             (unsigned(Q::field<Id,0xf0,H>(this)&255)<<16)|
             (unsigned(p->getPowerState()&255)<<24);
        if(identity){
            constexpr unsigned N=Q::nhiSize;
            a[7]=unsigned(Q::field<uint8_t,0xc0,N>(identity)&1)|
                 (unsigned(Q::field<Id,0xb0,N>(identity)!=0)<<1)|
                 (unsigned(Q::field<Id,0xb8,N>(identity)!=0)<<2)|
                 ((Q::field<uint32_t,0xc4,N>(identity)&255)<<8)|
                 ((Q::field<uint32_t,0xcc,N>(identity)&255)<<16)|
                 ((Q::field<uint32_t,0xd0,N>(identity)&255)<<24);
        }
        a[8]=unsigned(lease.step)|(unsigned(lease.first)<<8)|(unsigned(lease.last)<<16)|
             (unsigned(lease.interrupted)<<24);
        a[9]=lease.writes|(lease.verified<<8)|(lease.scans<<16);
        a[10]=lease.command|(uint32_t(lease.status)<<16);
        a[11]=lease.express|(denied()<<16)|(power.denied<<24);
        if(sample){
            a[12]=sample->cfg.command|(uint32_t(sample->status)<<16);
            a[13]=sample->cfg.status|(uint32_t(sample->express)<<16);
            a[14]=sample->cfg.msi;a[15]=sample->cfg.msix;
            a[16]=1|(unsigned(sample->sameOwner)<<1)|(unsigned(sample->same(origin))<<2)|
                  (unsigned(sample->map.valid())<<3)|(unsigned(sample->coldInfo())<<4)|
                  (unsigned(sample->cfg.pm)<<8);
        }else{
            // The re-entrant timer only updates in-memory counters. Publish
            // them from the normal PM/owner events after the call unwinds.
            a[12]=pm.deferred;a[13]=pm.waits;
            a[14]=uint32_t(pm.firstDeferred);a[15]=uint32_t(pm.firstDeferred>>32);
        }
        {
            Poll029::Lock guard(lock);
            a[17]=unsigned(io.mode)|(unsigned(accessible)<<4)|(unsigned(retained)<<5)|
                  (unsigned(hw[0]||hw[1])<<6)|(unsigned(miscValue!=0)<<7)|
                  ((hops&0xffff)<<8)|(unsigned(io.record.firstKind)<<24);
            a[18]=io.record.firstBad;
            a[19]=uint32_t(io.record.rejected);
            a[20]=uint32_t(io.record.forwarded);
            a[21]=uint32_t(io.record.reads);
            a[22]=uint32_t(io.mask);a[23]=uint32_t(io.mask>>32);
        }
        a[24]=(p->getDesiredPowerState()&0xff)|
              (unsigned(pm.zero)<<8)|(unsigned(pm.scope)<<9)|(unsigned(pm.delayed)<<10)|
              (unsigned(pm.wrong)<<11)|(unsigned(pm.requested)<<12)|
              (unsigned(pm.inside)<<13)|(unsigned(pm.pending)<<14)|(unsigned(pm.timerLost)<<15)|
              ((pm.calls&0xffff)<<16);
        a[25]=(pm.before&0xffff)|(pm.serial()<<16);
        trace.publishing=true;
        if(!p->setProperty("ASM035WakeHistory",static_cast<void *>(trace.record),
                           trace.count*sizeof(trace.record[0])))
            IOLog("ASM4242PollHAL: failed to store wake history\n");
        trace.publishing=false;
    }
    bool unchangedOff(){
        const auto v=picture();
        if(!origin.same(v))return trace.reject(Gate::Changed);
        if(v.cfg.command!=PCI030::off)return trace.reject(Gate::Nonzero);
        return v.valid(PCI030::off) || trace.reject(Gate::Pci);
    }
