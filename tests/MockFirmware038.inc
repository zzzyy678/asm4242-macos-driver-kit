// Host-only stub. Never loads, interprets or calls the machine's ACPI.
static unsigned sleeps038=0;
static bool forceBootFlag038=false;
static std::function<void()> onSleep038;
static bool PE_parse_boot_argn(const char *s,uint32_t *,unsigned n){
    assert(!strcmp(s,"tbtflags") && n==4);return forceBootFlag038;
}
static void IOSleep(unsigned ms){
    assert(ms==50 && !held);++sleeps038;
    if(onSleep038)onSleep038();
}
struct IOACPIPlatformDevice:IOService {
    bool okay=true;
    unsigned fail=0,bad=0,empty=0;
    std::vector<unsigned> commands;
    std::function<void()> onRequest;
    int validateObject(const char *s){
        assert(!strcmp(s,"M625"));return okay?0:kIOReturnNotReady;
    }
    int evaluateObject(const char *s,OSObject **result,OSObject **args,unsigned n){
        assert(okay && n==2 && !*result && !strcmp(s,"M625") && !held);
        auto cmd=dynamic_cast<OSNumber *>(args[0]);
        auto timeout=dynamic_cast<OSNumber *>(args[1]);
        assert(cmd && timeout && timeout->value==1000);
        unsigned code=cmd->unsigned32BitValue();
        assert(commands.size()<2 && code==(commands.empty()?0x180U:0x102U));
        commands.push_back(code);
        if(onRequest)onRequest();
        unsigned seq=unsigned(commands.size());
        if(empty!=seq)*result=new OSNumber(bad==seq?0:seq==1?0xf0100:0x100);
        return fail==seq?kIOReturnNotReady:kIOReturnSuccess;
    }
};
static IOACPIPlatformDevice *firmware038=nullptr;
OSObject *OSObject::fromPath(const char *s){
    assert(!strcmp(s,"IOACPIPlane:/_SB"));if(firmware038)firmware038->retain();
    return firmware038;
}
