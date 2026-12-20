// A probe-only personality. Limit vector allocation before the native Apple
// driver first asks for IOInterruptSpecifiers. Do not claim or reset the device.
class ASM4242InterruptPolicy : public IOService {
    OSDeclareDefaultStructors(ASM4242InterruptPolicy)
public:
    IOService *probe(IOService *provider, SInt32 *) override {
        auto pci = OSDynamicCast(IOPCIDevice, provider);
        if (!Scope038::Scope::usb049(pci) || pci->configRead32(0) != 0x24261b21U ||
            (pci->configRead32(8) >> 8) != 0x0c0330 || pci->isOpen()) return nullptr;
        UInt8 offset = 0;
        if (pci->findPCICapability(kIOPCIMSIXCapability, &offset) && offset) {
            // Only interrupt index 0 was registered by the native driver.
            const uint32_t wanted = 1;
            IOReturn rc = pci->configureInterrupts(kIOInterruptTypePCIMessagedX, 1, wanted);
            pci->setProperty("ASM4242MSIXWanted", (uint64_t)wanted, 32);
            pci->setProperty("ASM4242MSIXRequest", (uint64_t)(uint32_t)rc, 32);
            if (rc == kIOReturnSuccess) {
                const char *state=prepareUsbCompletion(pci,offset);
                pci->setProperty("ASM4242Completion",state);
                return nullptr;
            }
        }
        // INTx can enumerate a device but incurs long delays on this board.
        const uint8_t pin = pci->configRead8(kIOPCIConfigInterruptPin);
        if (pin >= 1 && pin <= 4) {
            IOReturn result = pci->configureInterrupts(kIOInterruptTypeLevel, 1, 1);
            pci->setProperty("ASM4242LevelRequest", (uint64_t)(uint32_t)result, 32);
        }
        return nullptr;
    }
};
OSDefineMetaClassAndStructors(ASM4242InterruptPolicy, IOService)
