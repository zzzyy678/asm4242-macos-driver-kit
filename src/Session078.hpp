    // The controller seeds peer047 before publishing Ready. From then on
    // only the sole active probe touches it. A close cannot be undone.
    struct Session078 {
        using Host=PeerOffer060::Host;
        unsigned state=0,count=0,reason=0,used=0,bootReason[2]{};
        // Offer numbers and vacancies are published across the probe and controller loops.
        // candidate047 is owned only by the controller loop.
        unsigned vacant=0,network=0;
        struct { unsigned port,result,before,after,link,slot,pm,writes; } trace080{};
        Scope038::Live048 sample048{};
        Host baseline[2]{};
        PeerOffer060::Peer peer047[2]{};
        unsigned offers047[2]{},empty047[2]{},candidate047[2]{},dual047=0;
        // Boot peers have no runtime offer number. Never treat zero == zero
        // as proof that a different device can take their place.
        unsigned bootVacant048=0,bootCandidate048=0,bootProbes048[2]{};
        PeerOffer060::Why identify047(unsigned slot,const PeerOffer060::Peer &p)const{
            using namespace PeerOffer060;
            if(slot<1 || slot>2 || read(count)==~0U)return WrongPort;
            for(unsigned i=0;i<2;++i){
                const auto &previous=peer047[i];
                if(!previous.router)continue;
                if(p.overlaps(previous) || p.router<=previous.router)return ReusedNode;
                if(p.uid==previous.uid && !p.sameDevice(previous))return DifferentBox;
                if(i==slot-1 && !p.sameDevice(previous)){
                    const unsigned seq=read(offers047[i]);
                    if(seq?read(empty047[i])!=seq:!(read(bootVacant048)&(1u<<i)))return DifferentBox;
                }
            }
            return OK;
        }
        enum : unsigned { Cold, Ready, Busy, Closed=4 };
        static unsigned read(const unsigned &v){return __atomic_load_n(&v,__ATOMIC_ACQUIRE);}
        static void save(unsigned &v,unsigned next){__atomic_store_n(&v,next,__ATOMIC_RELEASE);}
        bool move(unsigned from,unsigned to){
            return __atomic_compare_exchange_n(&state,&from,to,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
        void close(){__atomic_fetch_or(&state,Closed,__ATOMIC_ACQ_REL);}
        bool begin(){
            if(move(Ready,Busy))return true;
            close();return false;
        }
        bool finish(PeerOffer060::Why why,const PeerOffer060::Peer &p,unsigned slot){
            save(reason,unsigned(why));
            if(why!=PeerOffer060::OK){close();return false;}
            peer047[slot-1]=p;
            save(offers047[slot-1],read(count)+1);
            save(used,read(used)|(1u<<(slot-1)));
            save(count,read(count)+1);
            return move(Busy,Ready);
        }
    };
