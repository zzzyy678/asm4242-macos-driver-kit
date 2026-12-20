#pragma once
// Measured on 25G241 x86_64. These are declarations of inherited services, with
// no definition of any Apple implementation. Recheck all slots after build.
#if !defined(ASM_POLL047) || defined(ASM_POLL046) || defined(ASM_POLL045) || defined(ASM_POLL044) || defined(ASM_POLL043) || defined(ASM_POLL042) || defined(ASM_POLL041) || !defined(__x86_64__) || defined(ASM_NATIVE_PM) || defined(ASM_NATIVE_IRQ) || defined(ASM_NATIVE_STANDBY) || defined(ASM025_OFFLINE) || defined(ASM_COLD028) || defined(ASM_POLL029) || defined(ASM_POLL030) || defined(ASM_POLL031) || defined(ASM_POLL032) || defined(ASM_POLL033) || defined(ASM_POLL034) || defined(ASM_POLL035) || defined(ASM_POLL036) || defined(ASM_POLL037) || defined(ASM_POLL038) || defined(ASM_POLL039) || defined(ASM_POLL0310) || defined(ASM_POLL0311) || defined(ASM_POLL0312) || defined(ASM_POLL0313) || defined(ASM_POLL0314) || defined(ASM_POLL0315) || defined(ASM_POLL0316) || defined(ASM_POLL0317) || defined(ASM_POLL0318) || defined(ASM_POLL0319)
#error "Expected the x86_64 ASM_POLL047 integration"
#endif
#include <IOKit/IOService.h>
#include <IOKit/pci/IOPCIDevice.h>
class IOMapper;
class IOInterruptEventSource;
class IOACPIPlatformDevice;
class AppleThunderboltNHI;
class AppleThunderboltNHIBufferMemoryBlock;
class IOThunderboltStatistics;
static_assert(sizeof(IOService)==0x88);

class AppleThunderboltGenericHAL : public IOService {
    OSDeclareDefaultStructors(AppleThunderboltGenericHAL)
    unsigned char opaqueGeneric[0x180-0x88];
public:
    void free() override;
    void systemWillShutdown(IOOptionBits) override;
    IOService *probe(IOService *, SInt32 *) override;
    bool start(IOService *) override;
    void stop(IOService *) override;
    bool finalize(IOOptionBits) override;
    IOWorkLoop *getWorkLoop() const override;
    using IOService::callPlatformFunction;
    IOReturn callPlatformFunction(const OSSymbol *,bool,void *,void *,void *,void *) override;
    IOReturn setPowerState(unsigned long,IOService *) override;
    unsigned long initialPowerStateForDomainState(IOPMPowerFlags) override;
    IOReturn powerStateWillChangeTo(IOPMPowerFlags,unsigned long,IOService *) override;
    virtual IOReturn startNHI();
    virtual IOReturn stopNHI();
    virtual bool isNHIStarted();
    virtual void registerInterruptCallback(OSObject *,void (*)(OSObject *));
    virtual uint32_t registerRead32(unsigned);
    virtual void registerWrite32(unsigned,unsigned);
    virtual uint16_t registerRead16(unsigned);
    virtual void registerWrite16(unsigned,unsigned short);
    virtual uint8_t registerRead8(unsigned);
    virtual void registerWrite8(unsigned,unsigned char);
    virtual IOReturn setupExclusiveAccess();
    virtual void destroyExclusiveAccess();
    virtual IOReturn acquireHardware(IOService *);
    virtual void releaseHardware(IOService *);
    virtual AppleThunderboltNHIBufferMemoryBlock *createMemoryBlock(unsigned long,unsigned);
    virtual void reprobePCI();
    virtual void registerPMCallback(OSObject *,void (*)(OSObject *,unsigned long));
    virtual unsigned long getPowerState();
    virtual unsigned getBootArgs();
    virtual void forcePowerState(unsigned long);
    virtual void enableDeepSleep(bool);
    virtual IOReturn unpoweredStart();
    virtual IOReturn poweredStart();
    virtual AppleThunderboltNHI *createNHI();
    virtual IOReturn setupPowerManagement();
    virtual void destroyPowerManagement();
    virtual void lateSleep();
    virtual void prePCIWake();
    virtual void earlyWake();
    virtual IOThunderboltStatistics *getStatistics();
    virtual unsigned halPMStateIOKitPMState(unsigned);
    virtual unsigned iokitPMStateToHALPMState(unsigned);
    virtual bool isDuringEarlyWake();
    virtual IOMapper *copyMapper();
    virtual unsigned getDebugBootArgs();
    virtual unsigned getConfigFlags();
    virtual void disableMMIOAccess(bool);
    virtual bool isMMIOAccessDisabled();
    virtual IOReturn enable();
    virtual void earlySleep();
    virtual IOReturn enablePowerManagement();
    virtual unsigned char getRouterID();
    virtual void setRouterID(unsigned char);
    virtual void trace(unsigned,unsigned,unsigned long long,unsigned long long,unsigned long long,unsigned long long);
    virtual unsigned registerRead32ForRange(unsigned,unsigned);
    virtual void registerWrite32ForRange(unsigned,unsigned,unsigned);
    virtual void fatalError(char const *,int);
    virtual IOReturn initRegisterLayout();
    virtual void *getRegisterLayout();
    virtual OSObject *getForceUpdateModeProperty();
    virtual uint64_t getTestBootArgs();
    virtual AppleThunderboltNHIBufferMemoryBlock *createBufferMemoryBlock(unsigned long,unsigned);
    virtual void registerDedicatedInterruptCallback(OSObject *,void (*)(OSObject *,int));
    virtual IOReturn setWorkLoopForInterrupt(int,IOWorkLoop *);
    virtual IOMapper *copyMapperForTXRing(unsigned short);
    virtual IOMapper *copyMapperForRXRing(unsigned short);
};
static_assert(sizeof(AppleThunderboltGenericHAL)==0x180);
class AppleThunderboltIntelPCIHAL : public AppleThunderboltGenericHAL {
    OSDeclareDefaultStructors(AppleThunderboltIntelPCIHAL)
    unsigned char opaquePCI[0x1c0-0x180];
public:
    void free() override;
    bool start(IOService *) override;
    bool finalize(IOOptionBits) override;
    uint32_t registerRead32(unsigned) override;
    void registerWrite32(unsigned,unsigned) override;
    uint16_t registerRead16(unsigned) override;
    void registerWrite16(unsigned,unsigned short) override;
    uint8_t registerRead8(unsigned) override;
    void registerWrite8(unsigned,unsigned char) override;
    IOReturn unpoweredStart() override;
    IOReturn poweredStart() override;
    IOReturn setupPowerManagement() override;
    void destroyPowerManagement() override;
    void earlyWake() override;
    IOMapper *copyMapper() override;
    void disableMMIOAccess(bool) override;
    bool isMMIOAccessDisabled() override;
    IOReturn enablePowerManagement() override;
    IOReturn initRegisterLayout() override;
    IOMapper *copyMapperForTXRing(unsigned short) override;
    IOMapper *copyMapperForRXRing(unsigned short) override;
    virtual IOPCIDevice *getPCIDevice();
    virtual uint32_t configRead32(unsigned char);
    virtual void configWrite32(unsigned char,unsigned);
    virtual uint16_t configRead16(unsigned char);
    virtual void configWrite16(unsigned char,unsigned short);
    virtual uint8_t configRead8(unsigned char);
    virtual void configWrite8(unsigned char,unsigned char);
    virtual void mmioWorkaround();
    virtual void handleInterrupt(IOInterruptEventSource *, int);
    virtual IOReturn configHandler(unsigned,IOPCIDevice *,unsigned);
};
static_assert(sizeof(AppleThunderboltIntelPCIHAL)==0x1c0);
class AppleThunderboltHALType4 : public AppleThunderboltIntelPCIHAL {
    OSDeclareDefaultStructors(AppleThunderboltHALType4)
    unsigned char opaqueType4[0x1c8-0x1c0];
public:
    void free() override;
    bool start(IOService *) override;
    bool finalize(IOOptionBits) override;
    IOReturn unpoweredStart() override;
    IOReturn poweredStart() override;
    AppleThunderboltNHI *createNHI() override;
    IOReturn setupPowerManagement() override;
    void destroyPowerManagement() override;
    IOMapper *copyMapper() override;
    void disableMMIOAccess(bool) override;
    virtual IOACPIPlatformDevice *getACPIDevice();
    virtual IOReturn resolveACPINode();
};
static_assert(sizeof(AppleThunderboltHALType4)==0x1c8);
