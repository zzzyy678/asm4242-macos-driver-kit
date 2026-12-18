#pragma once
#include "Access029.hpp"
// 25G241, current single-peer trial. Only consume validated copies from
// the existing sampler. No Apple object, descriptor or address is stored.
namespace Flow034 {
using Poll029::Key;
using Poll029::Id;
using Poll029::Image;
using Poll029::paths;
using Poll027::View;
constexpr Id txMask=((Id(1)<<paths)-1)&~Id(1),rxMask=txMask<<paths;
struct Watch {
    Id since=0,longest=0;
    void note(Id now,bool pending,bool moved){
        if(!pending){since=0;return;}
        if(!since || moved || now<since)since=now;
        if(now-since>longest)longest=now-since;
    }
};
struct Point {
    Id hop=0,epoch=0,tick=0,ns=0,samples=0;
    Id size=0,options=0,asked=0,initial=0,cp=0;
    Id deviceSteps=0,deviceWraps=0,postSteps=0,postWraps=0;
    Id prepared=0,retired=0,retiredSteps=0,retiredWraps=0;
    Id room=0,waiting=0,done=0,unposted=0;
    Watch device{},software{},prepare{};
    static void progress(Id &steps,Id &wraps,unsigned prev,unsigned next,unsigned depth){
        if(next<prev)++wraps;
        steps+=View::distance(prev,next,depth);
    }
    // A wrap between observations may be invisible. Counts are lower bounds.
    // TX has a same-loop software view. RX is a different loop, so only
    // the two hardware indexes are considered there. Zero RX room means
    // no buffers are posted ahead of the device, not a diagnosed overflow.
    __attribute__((noinline)) void note(Key k,const Image &im,const View *tx,Id serial,Id now){
        const unsigned depth=im.ring.depth();
        const unsigned hw=k.device(im.cp),host=k.posted(im.cp);
        const bool changed=epoch!=im.ring.epoch || hop!=k.hop() || size!=im.length || now<ns;
        if(changed){
            *this=Point{};
            epoch=im.ring.epoch;hop=k.hop();size=im.length;
            initial=cp=im.cp;
            if(tx){retired=tx->retired;prepared=tx->prepared;}
        }else if(serial!=tick+1){
            // A gap (e.g. another active hop) ends each observation window.
            // Preserve prior maxima but never count missed polls as a stall.
            device.since=software.since=prepare.since=0;
        }
        const unsigned oldHw=k.device(uint32_t(cp)),oldHost=k.posted(uint32_t(cp));
        progress(deviceSteps,deviceWraps,oldHw,hw,depth);
        progress(postSteps,postWraps,oldHost,host,depth);
        ++samples;tick=serial;ns=now;cp=im.cp;
        options=im.options;asked=im.ring.options;
        const unsigned distance=View::distance(hw,host,depth);
        if(tx){
            const unsigned sw=tx->retired;
            progress(retiredSteps,retiredWraps,unsigned(retired),sw,depth);
            waiting=distance;
            done=View::distance(sw,hw,depth);
            unposted=View::distance(host,tx->prepared,depth);
            room=depth-1-View::distance(sw,tx->prepared,depth);
            device.note(now,waiting!=0,oldHw!=hw);
            software.note(now,done!=0,retired!=sw);
            prepare.note(now,unposted!=0,oldHost!=host);
            retired=sw;prepared=tx->prepared;
        }else{
            room=distance;
            prepare.note(now,!room,oldHost!=host);
        }
    }
};
// Same validation for the single and multi-ring observers. Callers
// independently check subscription and direction cardinality.
inline bool validImage(Key k,const Image &im,const View *v){
    return im.ring.epoch && im.valid(k) && im.ring.depth()>=2 &&
           im.ring.depth()<=Poll027::maxDepth && k.posted(im.cp)<im.ring.depth() &&
           bool(v)!=k.rx() && (!v || (v->valid(v->binding,k) && v->cp==im.cp &&
           v->depth==im.ring.depth() && v->size==im.length && v->options==im.options));
}
// Fixed-size little-endian, one atomic IORegistry OSData value. A point
// is current only when its tick matches this record. On detach the old
// point remains marked historical until a fresh generation is observed.
struct Snapshot {
    Id version=0x03400001,tick=0,ns=0,selected=0,multiple=0,skipped=0;
    Point tx{},rx{};
    void begin(Id mask,Id serial,Id now){
        tick=serial;ns=now;selected=mask;
        const Id a=mask&txMask,b=mask&rxMask;
        if((a&(a-1)) || (b&(b-1)))++multiple;
    }
    void sample(Key k,const Image &im,const View *v){
        if(!k.valid() || !k.hop())return;
        if(!tick || !ns || (selected&(k.rx()?rxMask:txMask))!=k.flag() || !validImage(k,im,v)){
            ++skipped;return;
        }
        (k.rx()?rx:tx).note(k,im,v,tick,ns);
    }
};
static_assert(sizeof(Watch)==16 && sizeof(Point)==28*8 && sizeof(Snapshot)==62*8);
}
