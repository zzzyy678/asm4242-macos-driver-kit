#pragma once
#include <stdint.h>

// The host is an ASM4242. Remote UIDs are opaque. Registry metadata
// cannot authenticate hardware or identify the media behind an enclosure.
namespace Identity085 {
using U=uint64_t;
constexpr bool hostUID(U uid){
    const U suffix=uid & 0xffffffffffffULL;
    return (uid>>48)==0x174c && suffix && suffix!=0xffffffffffffULL;
}
constexpr bool peerUID(U uid){return uid && uid!=~U(0);}
constexpr bool routerID(U n){return n && n<0xffff;}
// Unpublished DROM metadata is distinct from malformed or partial metadata.
// A single 64-bit value fits the three DROM fields plus the router ID.
constexpr U peerModel(U router,unsigned present,U vendor,U product,U revision){
    if(!routerID(router))return 0;
    if(!present)return router;
    if(present!=7 || !vendor || vendor>=0xffff || !product || product>=0xffff ||
       !revision || revision>0xff)return 0;
    return router | (vendor<<16) | (product<<32) | (revision<<48);
}
} // namespace Identity085
