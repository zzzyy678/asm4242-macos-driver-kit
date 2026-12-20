#pragma once
#include <stdint.h>

// This board exposes exactly eight MSI-X entries in the xHCI BAR. The
// native driver services multiple event rings from one registered interrupt.
// Only a stopped, unopened controller is eligible, before MSI-X is enabled.
struct UsbInterruptLayout {
    uint32_t table, pending;
    bool matches(uint64_t physical, uint64_t bytes, uint16_t msix, const uint32_t (&bar)[5]) const {
        return physical && !bar[1] && !bar[3] && physical==bar[2] && bytes==bar[4] && valid(bytes,msix);
    }
    bool valid(uint64_t bytes, uint16_t msix) const {
        return msix==7 && bytes==0x8000 && !(table&7) && !(pending&7) &&
            table>=0x1000 && pending>=0x1000 && table<=bytes-128 && pending<=bytes-8 &&
            (table+128<=pending || pending+8<=table);
    }
    template<class Idle>
    static const char *pairCompletion(volatile uint32_t *entries,
                                      volatile const uint32_t *pendingBits, Idle idle) {
        if (!idle() || (*pendingBits & 255)) return "busy";
        auto second=entries+4;
        if (entries[3]!=0 || second[3]!=1) return "mask";
        // Never synthesize a vector, use only the allocation for this
        // function. Leave a populated second entry alone.
        if (second[0] || second[1] || second[2]) return "occupied";
        const uint32_t message[]={entries[0],entries[1],entries[2]};
        if (!message[0] || (message[0]&3) || message[1]==0xffffffffU ||
            !message[2] || message[2]==0xffffffffU) return "no allocation";
        if (!idle() || second[3]!=1 || (*pendingBits&255)) return "changed";
        for (unsigned i=0;i<3;++i) second[i]=message[i];
        bool ok=true;
        for (unsigned i=0;i<3;++i)
            if (second[i]!=message[i] || entries[i]!=message[i]) ok=false;
        if (ok && idle() && !(*pendingBits&255) && !entries[3] && second[3]==1) {
            second[3]=0;
            if (second[3]==0) return "paired";
        }
        second[3]=1;
        if (second[3]==1)
            for (unsigned i=0;i<3;++i) second[i]=0;
        return "readback failed";
    }
};
