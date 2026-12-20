// Temporary observations for a single dual-port match, never a new ring
// owner. No queue pointers, DMA data or cursor snapshots survive the probe.
struct Bridge046 {
    struct Rings {
        uint32_t tx=0,rx=0,txLife=0,rxLife=0,starts=0;
        Id mask=0;
        bool same(const Rings &b)const{
            return tx==b.tx && rx==b.rx && txLife==b.txLife && rxLife==b.rxLife && starts==b.starts && mask==b.mask;
        }
    } rings{};
    // prior, expectedLane and incoming are inputs from the serialized
    // storage probe. apple and pci are observed independently on each walk.
    PeerOffer060::Peer prior{};
    Id expectedLane=0,incoming=0,apple=0,pci=0;
    // One immutable view for this probe and every confirmation. Departure
    // is provisional until the selected port and both PCI planes agree.
    unsigned side=0,retired048=0;
    // Observed anew by each walk. Never inherit a previous register sample.
    Scope038::Live048 selected{};
    void inherit(const Bridge046 &b){
        prior=b.prior;expectedLane=b.expectedLane;incoming=b.incoming;side=b.side;
        retired048=b.retired048;
    }
    Id lane=0,link=0,service=0,transmitter=0,local=0,ip=0;
    uint32_t offered=0,remote=0;
    bool same(const Bridge046 &b)const{
        return selected.same(b.selected) && apple==b.apple && pci==b.pci && lane==b.lane && link==b.link && service==b.service &&
               transmitter==b.transmitter && local==b.local && ip==b.ip &&
               offered==b.offered && remote==b.remote;
    }
    bool valid()const{
        const Id ids[]={lane,link,service,transmitter,local,ip};
        for(unsigned i=0;i<6;++i){
            if(!ids[i] || ids[i]>PeerOffer060::maxID)return false;
            for(unsigned j=0;j<i;++j)if(ids[i]==ids[j])return false;
        }
        return true;
    }
    // Called with the HAL lock held. Check the existing software shadow
    // and recorded startup readbacks. Derive hop IDs from the active pair.
    bool pair(const Access &io,Rings &out)const{
        const auto &log=io.record;
        if(log.failures || log.resetFailures || log.attempts!=log.completed ||
           (io.mask&~control)!=io.verified047)return false;
        unsigned tx=0,rx=0;
        for(unsigned i=1;i<paths;++i){
            if(io.mask&Key{i}.flag())tx=i;
            if(io.mask&Key{paths+i}.flag())rx=i;
        }
        if(!tx || !rx || io.mask!=(control|Key{tx}.flag()|Key{paths+rx}.flag()))return false;
        const auto &a=io.ch[tx],&b=io.ch[paths+rx];
        auto good=[](const Channel &ch,uint32_t flags){
            return ch.options==flags && ch.stage==3 && ch.size==ch.depth() &&
                   ch.depth()>=2 && ch.depth()<=Poll027::maxDepth && ch.base() &&
                   !ch.clearPending && ch.epoch && ch.lifetime && ch.published<ch.depth();
        };
        const bool paired=(offered & remote & 1)!=0;
        const unsigned flags=enable | (paired?(1U<<28):0);
        if(!good(a,flags) || !good(b,flags|(paired?tx<<12:0U)))return false;
        out={a.epoch,b.epoch,a.lifetime,b.lifetime,log.starts,io.mask};
        return true;
    }
};
