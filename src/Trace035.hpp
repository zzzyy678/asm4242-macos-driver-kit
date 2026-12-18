#pragma once
#include "PCI030.hpp"
namespace Trace035 {
// One bounded, pointer-free record per administrative transition, never per
// packet. The durable copy lives on the still-attached UHI0, not a child
// that disappears if IOThunderboltController fails to start.
enum class Event:unsigned {
    Bound=1, Register, Registered, Requested, PM, Wake, Decode, Master, Access,
    BeforeApple, Powered, AfterApple, Timer, Owner, Detach, Finish, Lost, Deny, ParentWait
};
enum class Gate:unsigned {
    Ready, Loop, Mapping, Identity, Inactive, Session, Denied, Bridges,
    Previous, Stage, Flags, Deadline, Rejected, Changed, Nonzero, Pci, Mask, Channels,
    Access, Queue, Power, Parent
};
struct Trace {
    static constexpr unsigned width=26,limit=28;
    uint32_t record[limit][width]{};
    unsigned count=0;
    Gate first=Gate::Ready,last=Gate::Ready;
    bool publishing=false;
    bool reject(Gate g){
        if(first==Gate::Ready)first=g;
        last=g;return false;
    }
    uint32_t *next(Event event,uint64_t now){
        if(publishing || count>=limit)return nullptr;
        auto row=record[count];
        row[0]=0x03500000|(count<<8)|unsigned(event);
        row[1]=uint32_t(now);row[2]=uint32_t(now>>32);
        row[3]=(unsigned(first)<<16)|unsigned(last);
        ++count;return row;
    }
};
static_assert(sizeof(Trace)<3000);
}
