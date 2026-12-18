#pragma once
// 25G241 IORegistry metadata from the fixed Mac Pro. May be absent when
// first matching. Never read a live PCIe control register to fill a gap.
namespace Scope038 {
struct Capability053 final {
    uint32_t express, device, link, slot;
    constexpr bool reports() const {
        return ((express & 0xf0)==0x40 || (express & 0xf0)==0x60) &&
            (link & 0x100000) && (!(express & 0x100) || (slot & 0x40));
    }
};
constexpr Capability053 board053[]={
    {0x142,0x8022,0x172f845,0x42580}, {0x52,0x12c8022,0x42e844,0},
    {0x162,0x8022,0x7ae844,0xd00}, {0x52,0x688022,0x436844,0},
    {0x162,0x8020,0x7b6811,0x40060}, {0x162,0x8020,0x17b6811,0x40060},
    {0x62,0x8022,0x2400811,0}, {0x62,0x8022,0x3400811,0},
    {0x12,0x8e22,0x436c11,0}, {0x12,0x8e22,0x436c11,0}
};
constexpr bool plan053(){
    for(unsigned i=0;i<10;++i){
        bool ext=i==4 || i==5;
        if(board053[i].reports()!=ext || (board053[i].device&7)!=(ext?0U:2U))return false;
        if(i<8 && Budget036::path[i].hp!=(i<3?0x32U:i==3?0x31U:ext?0x30U:0U))return false;
    }
    return true;
}
static_assert(plan053());
inline bool equal053(IOService *service,const char *key,uint32_t n){
    OSObject *value=service->copyProperty(key);
    auto number=OSDynamicCast(OSNumber,value);
    const bool same=number && number->unsigned64BitValue()==n;
    OSSafeReleaseNULL(value);
    return same;
}
// LinkCapabilities is published by constructProperties. The other fields
// are set later by the bridge driver. Don't wait for it at first match.
__attribute__((noinline)) inline bool check053(IOService *service,unsigned i,bool late){
    if(!service || i>=10 || service->isInactive() ||
        service->getProperty("ASM4242-Port016") || service->getProperty("PCIHotplugCapable") ||
        service->getProperty("pci-splay-mask") || service->getProperty("pci-max-payload-size") ||
        service->getProperty("pci-ep-max-read-request-size"))return false;
    const auto &q=board053[i];
    if(!equal053(service,"IOPCIExpressLinkCapabilities",q.link))return false;
    if(late && (!equal053(service,"IOPCIExpressCapabilities",q.express) ||
            !equal053(service,"IOPCIExpressDeviceCapabilities",q.device) ||
            (q.slot ? !equal053(service,"IOPCIExpressSlotCapabilities",q.slot)
                    : service->getProperty("IOPCIExpressSlotCapabilities")!=nullptr)))return false;
    return !service->isInactive();
}
} // namespace Scope038
