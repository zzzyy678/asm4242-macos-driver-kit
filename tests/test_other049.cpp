// Simulated two-hop board. Rebase the independent registry sample instead
// of feeding the compiled profile back to the driver as observations.
#include "Mock038.hpp"

int main(){
    static_assert(Budget036::firstBridge==2 && !Board049::reviewed);
    IOPCIDevice nhi,dp,ports[2];
    IOService bus,pp,links[2],prep;
    Fabric036 f;
    f.prepare(nhi,dp,ports,bus,pp,links);
    using Scope=Scope038::Scope;
    Scope original;
    assert(!original.check(&nhi));
    f.dev[2]->m->provider=nullptr;
    f.link[1]->m->children.clear();
    f.dev[2]->number=28;f.dev[2]->fn=3;
    f.dev[2]->m->props["vendor-id"]=f.word(0x8086);
    f.dev[2]->m->props["device-id"]=f.word(0x1234);
    const char *bdf[]={"0:28:3(111:244)","111:0:0(112:244)",
        "112:0:0(180:244)","112:1:0(115:179)","112:2:0(114:114)","112:3:0(113:113)",
        "114:0:0","113:0:0"};
    const char *suffix[]={"","/BRG0@0","/BRG0@0/BPD0@0","/BRG0@0/BPD1@10000",
        "/BRG0@0/BPD2@20000","/BRG0@0/BPD3@30000","","/BRG0@0/BPD3@30000/NHI0@0"};
    std::string base="IOACPIPlane:/_SB/PC02@0/RP05@1c0003";
    for(unsigned i=2;i<10;++i){
        auto &props=f.dev[i]->m->props;
        props["pcidebug"]=f.object<OSString>(bdf[i-2]);
        if(i!=8)props["acpi-path"]=f.object<OSString>((base+suffix[i-2]).c_str());
        auto &bytes=static_cast<OSData *>(props.at(i<8?"ranges":"assigned-addresses"))->payload;
        if(i<8){
            for(unsigned offset:{11,23})bytes[offset]+=0x10;
            if(i<6)for(unsigned offset:{36,48})bytes[offset]+=1;
        }else for(unsigned offset=0;offset<bytes.size();offset+=20){
            bytes[offset+2]-=11;bytes[offset+11]+=0x10;
        }
    }
    // Independent observations of a nonzero xHCI offset and separated NHI BARs.
    auto &usb=static_cast<OSData *>(f.usb.m->props.at("assigned-addresses"))->payload;
    auto &host=static_cast<OSData *>(nhi.m->props.at("assigned-addresses"))->payload;
    usb[9]=0x80;host[10]=0x64;host[30]=0x6a;
    const uint64_t children[]={500,501};
    for(unsigned i=0;i<2;++i){
        auto child=f.object<IORegistryEntry>();
        child->describe("IORegistryEntry",0x38);child->m->entry=children[i];
        child->m->props["acpi-path"]=f.object<OSString>((base+suffix[2+i]+(i?"/STB1@0":"/STB0@0")).c_str());
        auto &p=ports[i];
        p.m->dtChildren={child};child->m->dtParent=&p;p.m->dtParent=f.dev[3];
        p.m->props["IOPCIExpressSlotStatus"]=f.object<OSNumber>(0);
        p.m->props["IOPCIExpressLinkStatus"]=f.object<OSNumber>(0x1011);
    }
    Scope verified;
    for(unsigned i=0;i<5;++i)assert(verified.check(&nhi));
    assert(verified.ready());
    auto stamp=verified.ids();
    assert(!stamp.values[0] && !stamp.values[1] && !stamp.values[8] && !stamp.values[9]);
    assert(!stamp.bind(0,123));
    prep.describe("ASM4242NativePrep",0x88);
    prep.m->provider=&nhi;nhi.m->children={&prep};
    auto publish=[&](const char *key,const void *bytes,unsigned size){
        auto data=f.object<OSData>();data->payload.resize(size);
        memcpy(data->payload.data(),bytes,size);prep.m->props[key]=data;
    };
    publish(Scope038::key,&stamp,sizeof(stamp));
    publish(Scope038::treeKey073,children,sizeof(children));
    Poll029::Reservation guard{};
    assert(guard.validate(&nhi));
    usb[9]=0;assert(!guard.validate(&nhi));usb[9]=0x80;
    host[30]=0x68;assert(!guard.validate(&nhi));host[30]=0x6a;
    assert(guard.validate(&nhi));
    for(unsigned i=0;i<18;++i){
        assert(bool(guard.identity(i))==(i>=2 && i!=8 && i!=9));
        if(!guard.identity(i))continue;
        IOService *n=i<8?f.dev[i]:i<16?f.link[i-8]:f.dev[i-8];
        ++n->m->entry;assert(!guard.validate(&nhi));--n->m->entry;
        assert(guard.validate(&nhi));
    }
    Scope038::Witness048 witness{};
    witness.host=stamp;witness.mask=1;
    for(unsigned i=0;i<2;++i){
        witness.children[i]=children[i];
        witness.bridges[i]=witness.emptyBridges[i]=links[i].m->entry;
    }
    witness.vendor[0]=1;witness.classCode[0]=0x060400;
    witness.link[0]=0x3011;witness.slot[0]=0x40;
    assert(witness.complete());
    for(unsigned i=0;i<14;++i){
        witness.host.values[i]^=stamp.values[i]?stamp.values[i]:321;
        assert(!witness.complete());witness.host=stamp;
    }
    assert(!strcmp(PeerScope061::forward061[0],
        "IOService:/AppleACPIPlatformExpert/PC02@0/AppleACPIPCI/RP05@1c,3/IOPP/BRG0@0/IOPP/BPD0@0"));
    assert(strstr(PeerScope061::reverse061[1],"/BPD3@3/IOPP/NHI0@0/"));
    IOACPIPlatformDevice acpi;
    firmware038=&acpi;
    ASM4242NativePrep denied;
    assert(!denied.start(&nhi) && acpi.commands.empty() && !Scope::usb049(&f.usb));
    firmware038=nullptr;
    for(auto x:f.dev)assert(!x->reads && x->writes.empty());
    puts("049 synthetic two-hop host: scope, resource checks, identity, firmware refusal passed.");
}
