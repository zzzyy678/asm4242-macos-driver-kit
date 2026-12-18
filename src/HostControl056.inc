    __attribute__((noinline)) bool choose056(unsigned slot){
        // Invoked only once, after registration and the last idle check.
        // A normal protected activation never offers either down adapter.
        if(!slot)return true;
        if(slot>3 || !chain() || h->power.phase!=Phase::Armed || h->power.fault!=Fault::None ||
           h->denied() || h->power.denied || !h->queued || !h->session.valid() ||
           h->identity!=n || h->reservation.reason()!=0)return false;
        auto pci=h->provider();
        const auto &v=h->reservation;
        if(!pci || pci->isInactive() || pci->getRegistryEntryID()!=v.identity(17))return false;
        if(slot==3){
            if(!automatic078)return false;
            HostChoice056::Owner second{c->getRegistryEntryID(),n->getRegistryEntryID(),h->getRegistryEntryID(),
                v.identity(17),v.identity(5),v.identity(13)};
            if(!h->choice078.reserve(2,second,prior,h->power.deadline))return false;
            slot=1;
        }
        HostChoice056::Owner owner{c->getRegistryEntryID(),n->getRegistryEntryID(),h->getRegistryEntryID(),
            v.identity(17),v.identity(3+slot),v.identity(11+slot)};
        return h->choice056.reserve(slot,owner,prior,h->power.deadline);
    }
    __attribute__((noinline)) void report056(){
        auto &choice=h->choice056;
        if(choice.state()==HostChoice056::Open)choice.expire(Poll029::ns());
        const auto v=choice.view();
        // Split state and ID so registry numbers never use the sign bit.
        number("ASM056Socket",v.slot);
        number("ASM056PCI",v.pci);
        number("ASM056Bridge",v.bridge);
        number("ASM056Port",v.word&HostChoice056::Taken?v.word&HostChoice056::Mask:0);
        number("ASM056Closed",(v.word&HostChoice056::Closed)!=0);
        number("ASM056Stage",v.word&HostChoice056::Taken?4:v.word&HostChoice056::Mask);
    }
