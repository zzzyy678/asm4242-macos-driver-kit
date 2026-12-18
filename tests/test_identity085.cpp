#include <initializer_list>
#include "Identity085.hpp"
#include <cassert>
#include <cstdio>

int main(){
    using namespace Identity085;
    constexpr U base=U(0x174c)<<48;
    assert(!hostUID(0) && !hostUID(base) && !hostUID(~U(0)));
    assert(!hostUID(base|0xffffffffffffULL));
    for(unsigned i=0;i<48;++i){
        const U uid=base|(U(1)<<i);
        assert(hostUID(uid));
        for(unsigned j=48;j<64;++j)assert(!hostUID(uid^(U(1)<<j)));
    }
    assert(!peerUID(0) && !peerUID(~U(0)));
    for(U i=0;i<65536;++i)assert(peerUID((i<<48)|0xabcd));
    for(U d=0;d<=0x10000;++d){
        const bool ok=d && d<0xffff;
        assert(bool(peerModel(d,0,0,0,0))==ok);
        assert(bool(peerModel(d,7,0x101,0x456,9))==ok);
    }
    for(unsigned i=1;i<7;++i)assert(!peerModel(2,i,1,1,1));
    for(U n:{U(0),U(0xffff),U(0x10000),~U(0)}){
        assert(!peerModel(2,7,n,1,1) && !peerModel(2,7,1,n,1) && !peerModel(2,7,1,1,n));
    }
    assert(!peerModel(2,7,1,1,256));
    assert(peerModel(2,7,1,3,4)==0x0004000300010002ULL);
    printf("085: UID boundaries, router range, DROM presence and field widths passed.\n");
}
