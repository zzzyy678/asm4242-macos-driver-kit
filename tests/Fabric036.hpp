#pragma once
// Kernel-independent IORegistry graph covering both controller functions.
struct Record036 {
    const char *bdf;
    unsigned pci,kind,dev,fn,hp;
    bool tunnel,tag;
    const char *payload;
};
#include "layouts036.inc"
struct Fabric036 {
    std::vector<std::unique_ptr<OSObject>> data;
    IOPCIDevice up[4],p2,usb;
    IOService above[3],b2;
    IOPCIDevice *dev[10]{};
    IOService *link[8]{};
    bool active=false;
    template<class T,class... Args> T *object(Args... args){
        auto val=std::make_unique<T>(args...);auto ptr=val.get();
        data.push_back(std::move(val));return ptr;
    }
    OSData *raw(const char *s){
        auto v=object<OSData>();
        for(;*s;s+=2){
            unsigned x=0;assert(s[1] && sscanf(s,"%2x",&x)==1);v->payload.push_back(x);
        }
        return v;
    }
    OSData *word(unsigned n){
        auto v=object<OSData>();
        for(unsigned i=0;i<4;++i)v->payload.push_back(n>>(8*i));
        return v;
    }
    void layout(const Record036 *records){
        for(unsigned i=0;i<10;++i){
            auto p=dev[i];const auto &x=records[i];auto &a=p->m->props;
            for(auto s:{"IOPCIHPType","IOPCIHotPlug","IOPCITunnelLinkChange","PCI-Thunderbolt","ASM4242-Port016",Budget036::tag})
                a.erase(s);
            p->number=x.dev;p->fn=x.fn;
            a["pcidebug"]=object<OSString>(x.bdf);
            a["vendor-id"]=word(x.pci&0xffff);a["device-id"]=word(x.pci>>16);
            a["class-code"]=word(x.kind);
            a["IOPCIResourced"]=kOSBooleanTrue;
            if(i<8)a["IOPCIConfigured"]=kOSBooleanTrue;
            if(x.hp)a["IOPCIHPType"]=object<OSNumber>(x.hp);
            if(x.tunnel)a["IOPCITunnelLinkChange"]=kOSBooleanTrue;
            if(x.hp==33)a["IOPCIHotPlug"]=kOSBooleanTrue;
            if(x.tag)a[records==unbounded036?"PCI-Thunderbolt":records==previous036?"ASM4242-Port016":"ASM4242-Root016"]=raw("01");
            const char *names[]={"IOPCIExpressCapabilities","IOPCIExpressDeviceCapabilities","IOPCIExpressLinkCapabilities","IOPCIExpressSlotCapabilities"};
            for(unsigned j=0;j<4;++j)if(observed053[i][j])a[names[j]]=object<OSNumber>(observed053[i][j]);
            a[i<8?"ranges":"assigned-addresses"]=raw(x.payload);
        }
    }
    void prepare(IOPCIDevice &pci,IOPCIDevice &dp,IOPCIDevice (&p)[2],
                 IOService &bus,IOService &pp,IOService (&bridge)[2]){
        for(unsigned i=0;i<4;i++)dev[i]=up+i;
        for(unsigned i=0;i<3;i++)link[i]=above+i;
        dev[4]=p;dev[5]=p+1;dev[6]=&p2;dev[7]=&dp;dev[8]=&usb;dev[9]=&pci;
        link[3]=&bus;link[4]=bridge;link[5]=bridge+1;link[6]=&b2;link[7]=&pp;
        for(unsigned i=0;i<10;i++){
            auto x=dev[i];
            x->m->power=2;x->m->entry=0x100000000ULL+i;
            if(i<8){
                auto s=link[i];
                s->describe("IOPCI2PCIBridge",0x88);
                s->m->entry=0x100000020ULL+i;s->m->power=2;
                s->m->provider=x;x->m->children={s};s->m->children.clear();
            }
            if(i){
                auto s=link[i<4?i-1:i<8?3:i-2];
                s->m->children.push_back(x);x->m->provider=s;
            }
        }
        layout(bounded036);
        active=true;
    }
    ~Fabric036(){
        if(!active)return;
        for(auto &x:data)assert(x->m->refs==1);
        for(auto x:dev)assert(x->m->refs==1);
        for(auto x:link)assert(x->m->refs==1);
    }
};
