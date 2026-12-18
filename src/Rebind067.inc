    // IOService detaches a candidate immediately after probe(). If it won
    // this category, the same candidate is attached again before start().
    // Remember registry numbers only. This can preserve an existing hold,
    // never release one, offer a ticket or select a remote device.
    struct Binding067 {
        uint64_t chain[11]{};
        unsigned depth=0;
        bool add(IOService *s){
            if(!s || s->isInactive() || depth>=11)return false;
            const auto id=s->getRegistryEntryID();
            if(!id || id>PeerOffer060::maxID)return false;
            for(unsigned j=0;j<depth;++j)if(chain[j]==id)return false;
            chain[depth++]=id;
            return true;
        }
        // Only short, active paths terminating at this board's HAL qualify
        // for the property-loss fallback. A deeper chain keeps normal matching.
        __attribute__((noinline)) bool take(IOService *s){
            if(!named(s,"IOThunderboltPort") || !add(s))return false;
            PeerScope061::Parents path(s);
            for(unsigned i=0;i<7;++i){
                auto c=path.next();
                if(!add(c))return false;
                if(!Poll029::exact(c,"IOThunderboltController",0x198))continue;
                auto n=path.next();auto h=path.next();auto u=path.next();
                return add(n) && add(h) && add(u) &&
                    Poll029::exact(n,"AppleThunderboltNHI",Poll029::Q::nhiSize) &&
                    OSDynamicCast(ASM4242PollHAL,h) &&
                    Poll029::exact(h,"ASM4242PollHAL",sizeof(ASM4242PollHAL)) &&
                    OSDynamicCast(IOPCIDevice,u) && path.valid();
            }
            return false;
        }
        bool equal(const Binding067 &a)const{
            if(!depth || depth!=a.depth)return false;
            for(unsigned i=0;i<depth;++i)if(chain[i]!=a.chain[i])return false;
            return true;
        }
    };
    Binding067 bound067{};
    uint64_t client067=0;
    unsigned type067=0;
    bool complete067=false;
    // probe and start are serialized for a candidate. No clock, work loop,
    // hardware operation, persistent service reference or new global state.
    __attribute__((noinline)) void bind067(IOService *s,unsigned role){
        type067=role;
        client067=getRegistryEntryID();
        complete067=client067 && client067<=PeerOffer060::maxID &&
                    bound067.take(s) && !isInactive() && getProvider()==s;
    }
    __attribute__((noinline)) unsigned startType067(IOService *s,bool &drift){
        if(!s || !type067 || isInactive() || getProvider()!=s || s->isInactive() ||
           client067!=getRegistryEntryID())return 0;
        unsigned type=matchPort(s);
        if(!complete067){
            // The old guard is still required for unsupported shapes.
            if(!type && protect061(s))type=up;
            return type==type067?type:0;
        }
        Binding067 now{};
        if(!now.take(s) || !bound067.equal(now) || isInactive() ||
           getProvider()!=s || s->isInactive())return 0;
        // A changed property must never turn a matched hold into a yield.
        // Block all new offers on this load, even if publication fails.
        if(type!=type067){
            drift=true;
            PortTrace037::log.mark();
        }
        return type067;
    }
