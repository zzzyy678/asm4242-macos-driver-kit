#pragma once
// 25G241 IORegistry metadata from the board profile. May be absent when
// first matching. Never read a live PCIe control register to fill a gap.
namespace Scope038 {
constexpr bool plan053(){
    for(unsigned i=Budget036::firstBridge;i<10;++i){
        bool ext=i==4 || i==5;
        if(board053[i].reports()!=ext || (board053[i].device&7)!=(ext?0U:2U))return false;
        if(i<8 && Budget036::path[i].hp!=(i<3?0x32U:i==3?0x31U:ext?0x30U:0U))return false;
    }
    return true;
}
static_assert(sizeof(board053)/sizeof(*board053)==10 && plan053());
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
    if(!service || i<Budget036::firstBridge || i>=10 || service->isInactive() ||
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
