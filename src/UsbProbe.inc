#include "UsbInterrupt.hpp"

// Probe-only quirk for the integrated U4P2 xHCI, restricted to function
// zero behind the ASM4242. No changes after the native USB driver starts.
static const char *prepareUsbCompletion(IOPCIDevice *pci, UInt8 msix) {
    auto parent=pci->getProvider();
    auto port=parent ? OSDynamicCast(IOPCIDevice,parent->getProvider()) : nullptr;
    auto bus=port ? port->getProvider() : nullptr;
    auto upstream=bus ? OSDynamicCast(IOPCIDevice,bus->getProvider()) : nullptr;
    if (!upstream || upstream->configRead32(0)!=0x24211b21U ||
        port->configRead32(0)!=0x24231b21U || port->getDeviceNumber()!=2 ||
        port->getFunctionNumber() || pci->getDeviceNumber() || pci->getFunctionNumber() ||
        pci->getProperty("ASM4242Completion")) return "topology";
    UInt8 pm=0, msi=0;
    if (!pci->findPCICapability(kIOPCIPowerManagementCapability,&pm) || !pm ||
        !pci->findPCICapability(kIOPCIMSICapability,&msi) || !msi) return "capabilities";
    auto inactiveIRQ=[&]() {
        return !pci->isOpen() && !pci->isInactive() && pci->configRead32(0)==0x24261b21U &&
            !(pci->configRead16(pm+4)&3) && !(pci->configRead16(msi+2)&1) &&
            pci->configRead16(msix+2)==7;
    };
    if (!inactiveIRQ()) return "active";
    auto sources=OSDynamicCast(OSArray,pci->getProperty("IOInterruptSpecifiers"));
    if (!sources || sources->getCount()!=1) return "allocation count";
    UsbInterruptLayout layout{pci->configRead32(msix+4),pci->configRead32(msix+8)};
    auto mapping=pci->mapDeviceMemoryWithRegister(kIOPCIConfigBaseAddress0);
    if (!mapping) return "map";
    const char *result="layout";
    if (mapping->getVirtualAddress() && layout.matches(mapping->getPhysicalAddress(),mapping->getLength(),
        pci->configRead16(msix+2),Budget036::usbBar) &&
        Scope038::Scope::usb049(pci) && inactiveIRQ()) {
        auto base=reinterpret_cast<volatile uint32_t *>(mapping->getVirtualAddress());
        bool wasEnabled=pci->setMemoryEnable(true);
        if ((pci->configRead16(kIOPCIConfigCommand)&2) && inactiveIRQ()) {
            uint32_t op=base[0]&255, caps=base[1];
            if (op>=32 && !(op&3) && (caps>>24)==4 && ((caps>>8)&0x7ff)==8) {
                auto idle=[&]() {
                    return inactiveIRQ() && !(base[op/4]&7) &&
                        (base[op/4+1]&0x1005)==1;
                };
                result=UsbInterruptLayout::pairCompletion(base+layout.table/4,base+layout.pending/4,idle);
            } else result="xhci caps";
        } else result="memory decode";
        if (!wasEnabled) pci->setMemoryEnable(false);
    }
    mapping->release();
    return result;
}
