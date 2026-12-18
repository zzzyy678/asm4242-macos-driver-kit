#pragma once
#include "Poll027.hpp"
// 25G241 Type4 in 32-bit index mode. The host serializes each call with
// a short lock. This layer never enters another gate, sleeps or calls Apple.
// Mask reads and writes are software only. No notification reads or writes,
// vector programming, PCI writes, DMA reset or synthetic descriptor updates.
namespace Poll029 {
using Poll027::Key;
using Poll027::Id;
constexpr unsigned count=Poll027::count, paths=Poll027::paths;
constexpr uint32_t cap=0x39640, misc=0x39864, imr=Poll027::maskBase;
constexpr uint32_t enable=Poll027::enabled;
constexpr uint64_t control=Poll027::control;
enum class Part : uint8_t { Bad,Cap,Software,Low,High,Doorbell,Size,Options,PDF };
struct Register {
    Key key;
    Part part;
    unsigned word;
    static Register decode(unsigned offset){
        constexpr Register bad={{count},Part::Bad,0};
        if(offset&3)return bad;
        if(offset==cap)return {{count},Part::Cap,0};
        if(offset==imr || offset==imr+4)return {{count},Part::Software,(offset-imr)/4};
        bool rx=false;
        if(offset<16*paths || (offset>=0x8000 && offset<0x8000+16*paths)){
            rx=offset>=0x8000;
            unsigned r=offset-(rx?0x8000U:0);
            constexpr Part parts[]={Part::Low,Part::High,Part::Doorbell,Part::Size};
            return {{(rx?paths:0)+r/16},parts[(r&15)/4],0};
        }
        if((offset>=0x19800 && offset<0x19800+32*paths) ||
           (offset>=0x29800 && offset<0x29800+32*paths)){
            rx=offset>=0x29800;
            unsigned r=offset-(rx?0x29800U:0x19800U);
            if(!(r&31) || (rx && (r&31)==4))
                return {{(rx?paths:0)+r/32},(r&31)?Part::PDF:Part::Options,0};
        }
        return bad;
    }
};
struct Channel {
    uint32_t low=0,high=0,size=0,options=0;
    uint16_t published=0,previous=0;
    // Subscriptions can change repeatedly without a new DMA ring.
    uint32_t epoch=0,lifetime=0;
    uint8_t stage=0,closedPair=0,txWrites=0;
    bool clearPending=false;
    bool running()const{return (options&enable)!=0;}
    bool pairedFrameRX(Key k)const{
        // Only the known receive data-ring layout: Valid, E2E and a
        // nonzero TX hop in range. Exclude ring 0, raw and unknown flags.
        constexpr uint32_t pairMask=0x7fU<<12;
        const unsigned tx=(options&pairMask)>>12;
        return k.rx() && k.hop() && tx && tx<paths &&
               (options&~pairMask)==(enable|(1U<<28));
    }
    unsigned depth()const{return size&0xffff;}
    bool base()const{return ((low|high)!=0) && !(low&15) && (high!=~0U || low<0xffff0000U);}
    bool accepts(Key k,Part p,uint32_t v)const{
        switch(p){
        case Part::Low: return !running() && !clearPending && !(v&15);
        case Part::High: return !running() && stage==1;
        case Part::Size:{
            const unsigned n=v&0xffff;
            if(running() || stage!=2 || !base() ||
               (v&(k.rx()?0xf0000000U:0xffff0000U)))return false;
            if(!k.hop())return n==(k.rx()?17U:10U);
            return n>=2 && n<=Poll027::maxDepth;
        }
        case Part::Doorbell:
            // The RX restart path can post just before enabling DMA.
            return (running() || (k.rx() && stage==3)) && depth()>=2 &&
                   !k.device(v) && k.posted(v)<depth();
        case Part::Options:
            // Keep the off path open during drain even after an unexpected
            // request. Do not let all-ones PCI reads program an option word.
            if(!(v&enable))return v!=0x7fffffffU;
            return v!=~0U && !running() && stage==3 && base();
        case Part::PDF:return k.rx();
        default:return false;
        }
    }
    void note(Key k,Part p,uint32_t v){
        switch(p){
        case Part::Low:
            low=v;high=0;size=0;published=0;stage=1;closedPair=0;
            previous=0;txWrites=0;lifetime=++epoch;break;
        case Part::High: high=v;stage=2;break;
        case Part::Size: size=v;stage=3;break;
        case Part::Doorbell:
            // Shadow only accepted IP producer writes. Never read DMA or
            // touch the device again to obtain the preceding cursor.
            if(!k.rx() && k.hop()){
                previous=published;
                if(txWrites<2)++txWrites;
            }
            published=uint16_t(k.posted(v));break;
        case Part::Options:
            options=v;
            if(!(v&enable)){stage=0;++epoch;}
            break;
        default:break;
        }
    }
};
struct Image {
    Channel ring{};
    uint32_t cp=0,options=0,length=0;
    bool valid(Key k)const{
        return k.valid() && ring.running() && ring.stage==3 && ring.base() &&
               length==ring.size && options!=~0U && (options&enable)!=0 &&
               k.posted(cp)==ring.published && k.device(cp)<ring.depth();
    }
};
struct Record {
    uint64_t forwarded=0,reads=0,requests=0,rejected=0;
    uint32_t firstBad=0,firstKind=0;
    struct Start {
        uint32_t order=0,hop=0,lifetime=0,asked=0,actual=0,posted=0,pdf=0;
    } tx{},rx{};
    uint32_t starts=0,resets=0,resetFailures=0;
    uint32_t attempts=0,completed=0,failures=0;
    uint64_t posts=0,steps=0,single=0;
    void post(const Channel &r,Key k,uint32_t v){
        if(k.rx() || !k.hop() || tx.hop!=k.hop() || tx.lifetime!=r.lifetime)return;
        const auto next=k.posted(v);
        const auto delta=next>=r.published?next-r.published:next+r.depth()-r.published;
        ++posts;steps+=delta;single+=delta==1;
    }
};
enum class Mode : uint8_t { Cold, Live, Drain, Closed };
struct Access {
    Mode mode=Mode::Cold;
    Id generation=0;
    uint64_t mask=0,admission=0;
    Channel ch[count]{};
    Record record{};
    // Independent launch readback for each frame ring. Keep the legacy
    // last-start record intact when the second IP session disconnects.
    Id verified047=0;
    bool active()const{return mode==Mode::Live;}
    bool mapped()const{return mode==Mode::Live || mode==Mode::Drain;}
    bool begin(Id id,uint64_t allowed){
        if(mode!=Mode::Cold || !id || (allowed&control)!=control || (allowed&~Poll027::channels))return false;
        generation=id;admission=allowed;mode=Mode::Live;
        return true;
    }
    bool reject(unsigned offset,unsigned why){
        if(!record.rejected){record.firstBad=offset;record.firstKind=why;}
        ++record.rejected;return false;
    }
    uint32_t word(unsigned n)const{return n<2?uint32_t(mask>>(n*32)):0;}
    bool request(unsigned wordIndex,uint32_t bits){
        if(wordIndex>1 || !mapped())return false;
        const unsigned shift=wordIndex*32;
        const auto next=(mask&~(0xffffffffULL<<shift)) | (uint64_t(bits)<<shift);
        const auto delta=next^mask;
        if((next&~admission) || (!active() && (next&~mask)))return false;
        // Apple does one bit per manager RMW. Reject an interleaved stale
        // set instead of silently dropping another ring's subscription.
        if(delta&(delta-1))return false;
        if(next&~mask){
            for(unsigned i=0;i<count;++i)
                if((delta&(1ULL<<i)) && (!ch[i].running() || ch[i].clearPending))return false;
        }
        for(unsigned i=0;i<count;++i)if(delta&(1ULL<<i))++ch[i].epoch;
        mask=next;
        ++record.requests;
        return true;
    }
    template<class Device>
    uint32_t read(Device &dev,unsigned offset){
        const Register reg=Register::decode(offset);
        if(!mapped() || reg.part==Part::Bad){
            reject(offset,1);return offset==cap?0:~0U;
        }
        if(reg.part==Part::Software)return word(reg.word);
        if(!active() && reg.part!=Part::Options){
            reject(offset,9);return offset==cap?0:~0U;
        }
        if(reg.part!=Part::Cap && !(reg.key.flag()&admission)){
            reject(offset,2);return ~0U;
        }
        ++record.reads;
        const auto value=dev.read(offset);
        if(reg.part==Part::Cap && value!=paths){reject(offset,3);return 0;}
        return value;
    }
    template<class Device>
    bool write(Device &dev,unsigned offset,uint32_t v){
        const Register reg=Register::decode(offset);
        if(!mapped())return reject(offset,4);
        if(reg.part==Part::Software)return request(reg.word,v) || reject(offset,5);
        if(!reg.key.valid() || !(reg.key.flag()&admission))return reject(offset,6);
        auto &ring=ch[reg.key.bit];
        const bool stopping=reg.part==Part::Options && !(v&enable);
        if(!active() && !stopping)return reject(offset,7);
        if(!ring.accepts(reg.key,reg.part,v))return reject(offset,8);
        // USB4 v2 table 12-26 requires the defaults when RX is disabled.
        // 25G241 stopDMA only removes Ring Valid. Normalize that exact
        // owner request in the original write, never while enabling DMA.
        // A repeated owner stop can carry the original disabled value
        // after an earlier stop has already cleared the hardware pair.
        // Remember just the known pair until the next descriptor base.
        const bool paired=stopping && ring.pairedFrameRX(reg.key);
        const auto pair=paired?uint8_t((ring.options>>12)&127):ring.closedPair;
        const bool clearPair=stopping && pair && (!v || v==((1U<<28)|(uint32_t(pair)<<12)));
        if(ring.clearPending && !clearPair)return reject(offset,10);
        if(clearPair)v=0;
        // On the observed IP path TX8 is already valid and RX8 has no
        // buffers. Only at that first RX start, latch Valid before the
        // E2E pair as in tb_ring_start. TX keeps its single DW write.
        bool prepare=reg.part==Part::Options && v==0x90008000U &&
            reg.key.bit==paths+8 && !record.attempts && record.starts==1 &&
            !ring.published && ring.depth()==4096 && ring.lifetime==1 &&
            record.tx.hop==8 && record.tx.actual==0x90000000U &&
            ch[8].options==0x90000000U && ch[8].depth()==4096 &&
            ch[8].lifetime==record.tx.lifetime && !ch[8].published && !ch[8].txWrites;
        if(prepare){
            const auto pdf=dev.read(offset+4);
            const auto cp=dev.read(reg.key.desc()+8);
            const auto old=dev.read(offset);
            if(pdf==~0U || cp==~0U || old&enable){
                ++record.failures;
                ring.note(reg.key,Part::Options,v);
                ring.clearPending=true;
                return reject(offset,14);
            }
            prepare=pdf==0x2000cU && cp==0 && old==0;
        }
        if(prepare){
            ++record.attempts;
            dev.write(offset,enable);
            ++record.forwarded;
            if(dev.read(offset)!=enable){
                // Quarantine this owner until a verified stop. Do not
                // mark the ring available or write a producer index.
                ++record.failures;
                ring.note(reg.key,Part::Options,v);
                ring.clearPending=true;
                return reject(offset,12);
            }
        }
        dev.write(offset,v);
        ++record.forwarded;
        // Flush the posted disable before returning to the Apple owner.
        // A failed disable must not make the map appear quiescent.
        if(clearPair)ring.closedPair=pair;
        if(stopping && (dev.read(offset)&(clearPair?~0U:enable))){
            if(clearPair)ring.clearPending=true;
            return reject(offset,10);
        }
        if(clearPair){
            // USB4 v2 table 12-24. Only after a verified disable and
            // before relinquishing this paired IP ring. The high half
            // is a device-owned producer and need not read back zero.
            if(paired && ring.depth()>=2 && ring.base()){
                const auto index=reg.key.desc()+8;
                dev.write(index,0);++record.forwarded;
                const auto cp=dev.read(index);
                if(reg.key.posted(cp) || reg.key.device(cp)>=ring.depth()){
                    ++record.resetFailures;
                    ring.clearPending=true;
                    return reject(index,11);
                }
                ring.published=0;
                ++record.resets;
            }
            ring.clearPending=false;
        }
        if(reg.part==Part::Low || reg.part==Part::Options)verified047&=~reg.key.flag();
        if(reg.part==Part::Options && !stopping && reg.key.hop() &&
           !(v&0x40000000U)){
            const bool rx=reg.key.rx();
            auto &s=rx?record.rx:record.tx;
            s={++record.starts,reg.key.hop(),ring.lifetime,v,dev.read(offset),
               ring.published,rx?dev.read(offset+4):0U};
            if(prepare){
                if(s.actual!=v || s.pdf!=0x2000cU){
                    ++record.failures;
                    ring.note(reg.key,Part::Options,v);
                    ring.clearPending=true;
                    return reject(offset,13);
                }
                ++record.completed;
            }
            if(s.actual==v && (!rx || s.pdf==0x2000cU))verified047|=reg.key.flag();
            if(!rx)record.posts=record.steps=record.single=0;
        }
        if(reg.part==Part::Doorbell)record.post(ring,reg.key,v);
        ring.note(reg.key,reg.part,v);
        if(stopping)mask&=~reg.key.flag();
        return true;
    }
    template<class Device>
    bool sample(Device &dev,Key k,Image &out)const{
        if(!active() || !k.valid() || !(k.flag()&mask))return false;
        const auto &r=ch[k.bit];
        if(!r.running())return false;
        out.ring=r;
        out.options=dev.read(k.option());
        if(!(out.options&enable) || out.options==~0U)return false;
        if(dev.read(k.desc())!=r.low || dev.read(k.desc()+4)!=r.high)return false;
        out.length=dev.read(k.desc()+12);
        out.cp=dev.read(k.desc()+8);
        return out.valid(k);
    }
    bool current(Key k,uint32_t epoch)const{
        return active() && (k.flag()&mask) && ch[k.bit].running() && ch[k.bit].epoch==epoch;
    }
    void drain(){if(active())mode=Mode::Drain;}
    bool quiescent()const{
        if(mask)return false;
        for(const auto &c:ch)if(c.running() || c.clearPending)return false;
        return true;
    }
    bool close(){
        if(mode!=Mode::Drain || !quiescent())return false;
        mode=Mode::Closed;
        return true;
    }
};
// Fresh physical readback only. No 0x37800 status reads and no writes.
// Must run after checking provider identity, D0, memory decode and ownership.
template<class Device> bool quietMasks(Device &dev){
    return dev.read(cap)==paths && dev.read(misc)==0 && dev.read(imr)==0 && dev.read(imr+4)==0;
}
template<class Device> bool idle(Device &dev){
    if(!quietMasks(dev))return false;
    for(unsigned i=0;i<count;++i){
        const Key k{i};
        const auto options=dev.read(k.option());
        if(options&enable)return false;
    }
    return quietMasks(dev);
}
struct Config {
    uint32_t pci,classCode,msi,msix;
    uint16_t command,status;
    uint8_t pm;
    bool valid()const{
        return pci==0x24251b21U && classCode==0x0c0340U &&
            (command==6 || command==0x406) && pm==1 && !(status&3) &&
            msi==0x00866805U && msix==0x000f7811U;
    }
};
static_assert(sizeof(Access)<=1536,"HAL-owned, never a timer stack local");
}
