#pragma once
// Single U4UP root with a bounded request for this board only. Read the *logical* allocations
// in IORegistry. An offline tunnel may have closed hardware apertures.
namespace Budget036 {
using U=uint64_t;
using Word=uint32_t;
constexpr U MiB=1ULL<<20;
constexpr U high=0x89a000000ULL;
constexpr U low=0xa4000000ULL;
constexpr U lastGpuCandidate=0xdc00000000ULL;
constexpr const char tag[]="ASM4242-Root016";
struct Range {
    Word type,hi,lo,parent,ph,pl,sh,sl;
    constexpr Range(Word kind,U base,U size):
        type(kind),hi(base>>32),lo(Word(base)),parent(kind),ph(hi),pl(lo),sh(size>>32),sl(Word(size)){}
    constexpr U start()const{return U(hi)<<32|lo;}
    constexpr U bytes()const{return U(sh)<<32|sl;}
    constexpr U end()const{return start()+bytes();}
    constexpr bool admits(const Range &x)const{
        return type==x.type && (!x.bytes() || (x.start()>=start() && x.end()<=end()));
    }
    constexpr bool intersects(const Range &x)const{
        return bytes() && x.bytes() && start()<x.end() && x.start()<end();
    }
};
static_assert(sizeof(Range)==32);
struct Bridge {
    const char *bdf;
    Word pci;
    unsigned dev,fn,hp,first,last;
    Range ranges[3];
    constexpr Bridge(const char *label,Word identity,unsigned device,unsigned function,unsigned role,
            unsigned a,unsigned b,unsigned m,unsigned mn,unsigned p,unsigned pn,unsigned io,unsigned n):
        bdf(label),pci(identity),dev(device),fn(function),hp(role),first(a),last(b),
        ranges{{0x82000000U,low+m*MiB,mn*MiB},{0xc2000000U,pn?high+p*MiB:0,pn*MiB},
                {0x81000000U,io,n}}{}
    constexpr bool admits(const Bridge &b)const{
        return first<b.first && b.last<=last && b.last>=b.first && ranges[0].admits(b.ranges[0]) &&
                ranges[1].admits(b.ranges[1]) && ranges[2].admits(b.ranges[2]);
    }
    constexpr bool conflicts(const Bridge &b)const{
        return !(last<b.first || b.last<first) || ranges[0].intersects(b.ranges[0]) ||
            ranges[1].intersects(b.ranges[1]) || ranges[2].intersects(b.ranges[2]);
    }
};
// Generated allocation predictions checked independently by fixture053.py.
// Exact values deliberately reject a different board or firmware layout.
constexpr Bridge path[]={
    {"0:2:1(116:255)",0x14db1022,2,1,0x32,116,255,0,16,0,16,0x8000,0x6000},
    {"116:0:0(117:255)",0x43f41022,0,0,0x32,117,255,0,16,0,16,0x8000,0x6000},
    {"117:0:0(122:255)",0x43f51022,0,0,0x32,122,255,6,10,0,16,0x8000,0x6000},
    {"122:0:0(123:255)",0x24211b21,0,0,0x31,123,255,6,10,0,16,0x8000,0x6000},
    {"123:0:0(191:255)",0x24231b21,0,0,0x30,191,255,12,4,8,8,0xb000,0x3000},
    {"123:1:0(126:190)",0x24231b21,1,0,0x30,126,190,8,4,0,8,0x8000,0x3000},
    {"123:2:0(125:125)",0x24231b21,2,0,0,125,125,7,1,0,0,0,0},
    {"123:3:0(124:124)",0x24231b21,3,0,0,124,124,6,1,0,0,0,0}
};
constexpr bool consistent(){
    if(path[0].ranges[0].end()>0xa5000000ULL || path[0].ranges[1].end()>lastGpuCandidate)return false;
    for(unsigned i=1;i<8;++i)if(!path[i<4?i-1:3].admits(path[i]))return false;
    for(unsigned i=4;i<8;++i){
        const auto &p=path[i];
        if(i<6 && (p.last-p.first<2 || p.ranges[0].bytes()<MiB))return false;
        for(unsigned j=4;j<i;++j)if(p.conflicts(path[j]))return false;
    }
    return true;
}
static_assert(consistent() && sizeof(path[0].ranges)==96);
constexpr Word usbBar[]={0x827d0010,0,0xa4700000,0,0x8000};
constexpr Word nhiBars[]={0x827c0010,0,0xa4600000,0,0x40000,0x827c0018,0,0xa4640000,0,0x10000};

struct Identity {
    U id[18];
    bool bind(unsigned i,U x){
        if(!x || i>=18 || id[i])return false;
        for(auto v:id)if(x==v)return false;
        id[i]=x;
        return true;
    }
    bool complete()const{for(auto v:id)if(!v)return false;return true;}
    bool same(const Identity &other)const{
        for(unsigned i=0;i<18;++i)if(!id[i] || id[i]!=other.id[i])return false;
        return true;
    }
};
enum class Why:unsigned {
    OK, Missing, Busy, Power, IdentityChanged, Hardware, Address, Mode, Ranges, Trigger,
    Child, Internal, Generation, Link, Incomplete, Unchecked
};
} // namespace Budget036
