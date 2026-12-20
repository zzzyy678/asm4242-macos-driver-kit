// Observed on 25G241 x86_64. The IOThunderboltController reads the second
// little-endian word from its service ancestry during start(). Width 2
// permits bonding. Apple still chooses the negotiated width and speed.
namespace Link076 {
constexpr uint32_t maxWidth=2;
constexpr uint32_t details[]={0,maxWidth};
static_assert(sizeof(details)==8);
static bool valid(IOService *hal){
    OSObject *raw=hal->copyProperty("linkDetails");
    auto d=OSDynamicCast(OSData,raw);
    const bool ok=d && d->getLength()==sizeof(details) && d->getBytesNoCopy() &&
        d->isEqualTo(details,sizeof(details));
    OSSafeReleaseNULL(raw);
    return ok;
}
// Call only after chain() has verified the exact controller class, size,
// provider and work loop. This is a readback of policy, never link status.
static uint32_t accepted(const IOService *controller){
    return Q::field<uint32_t,0xe0,0x198>(controller);
}
}
