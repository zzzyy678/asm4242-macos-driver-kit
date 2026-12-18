// Called only during the selected host diagnostic and remote probe.
// In 25G241 even copyProperty("IOPCIExpressLinkStatus") can dispatch a
// parent bridge checkLink(). Read a retained snapshot of the property
// table instead. Never serialize an object in this path. A non-numeric
// link (including OSSerializer), stale data or an allocation failure must
// preserve our hold. These two words alone never establish an empty port.
__attribute__((noinline)) static bool quietPort065(IOPCIDevice *pci){
    if(!pci || pci->isInactive())return false;
    OSDictionary *snapshot=pci->dictionaryWithProperties();
    if(!snapshot)return false;
    auto slot=OSDynamicCast(OSNumber,snapshot->getObject("IOPCIExpressSlotStatus"));
    auto link=OSDynamicCast(OSNumber,snapshot->getObject("IOPCIExpressLinkStatus"));
    const bool ok=slot && link && slot->unsigned64BitValue()==0 &&
        link->unsigned64BitValue()==0x1011 &&
        snapshot->getObject("IOPCIConfigured")==kOSBooleanTrue &&
        snapshot->getObject("IOPCIResourced")==kOSBooleanTrue &&
        snapshot->getObject("IOPCITunnelLinkChange")==kOSBooleanTrue &&
        !snapshot->getObject("IOPCIOnline") && !snapshot->getObject("IOPCITunnelBootDefer") &&
        !snapshot->getObject("Terminate Reason") && !snapshot->getObject("assigned-addresses");
    snapshot->release();
    return ok && !pci->isInactive() && !pci->getBusyState() && pci->getPowerState()==2;
}
