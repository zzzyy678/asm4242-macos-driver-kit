// Focus on changes between successful walks. A vanished child is only
// normal if it was already absent when the reconnect was selected.
namespace Continuity073 {
using namespace Residue073;
#ifdef DRAFT073
constexpr bool draft=true;
#else
constexpr bool draft=false;
#endif
static void depart(Scene &s){
    s.issue(Connect);s.attach(0,true);s.probe(true,Offered,0);s.detach();
    s.token.value=s.q.number("ASM061AAt");
}
static void run(){
    unsigned unstable=0,ok=0,other=0;
    const unsigned base=checks;
    for(unsigned chosen:{1,2}){
        for(bool missing:{false,true})for(unsigned moment:{0,1,2,3})exercise([&](Rack &q){
            Scene s(q,chosen);
            depart(s);
            auto &children=q.p[s.index].m->dtChildren;
            auto node=children.at(0);
            if(missing)children.clear();
            s.issue(Reconnect);
            auto flip=[&](){if(missing)children={node};else children.clear();};
            if(moment==0)flip();
            s.attach(1,false);
            unsigned hits=0;
            auto &hook=s.w.disk.m->copyHook;
            hook=[&](const char *key){
                if(!strcmp(key,"UID") && ++hits==moment)flip();
            };
            bool stable=moment==3;
            s.probe(draft || stable,(draft || stable)?Offered:Refused,1);
            hook=nullptr;assert(hits==2);
            if(stable)++ok;else ++unstable;
        });
        // Repeat a same-path replacement with a different registry ID.
        // Mutate the synthetic publication with it to exercise the latch.
        for(unsigned phase:{0,1,2})for(unsigned round:{0,1})for(unsigned side:{0,1})exercise([&](Rack &q){
            Scene s(q,chosen);
            if(round)depart(s);
            auto d=dynamic_cast<OSData *>(q.prep038.m->props.at("ASM040Placeholders"));
            assert(d && d->payload.size()==16);
            auto replace=[&](){
                auto &node=q.p[side].m->dtChildren.at(0);
                auto other=q.fabric.object<IORegistryEntry>();
                other->describe("IORegistryEntry",sizeof(*other));
                other->m->props=node->m->props;other->m->dtParent=&q.p[side];
                uint64_t n=node->m->entry+0x100000000ULL;
                other->m->entry=n;node=other;
                memcpy(d->payload.data()+8*side,&n,sizeof(n));
            };
            if(!phase){
                replace();
                auto result=s.admin(round?Scene::again:Scene::connect,&s.token);
                assert(result==(draft?kIOReturnSuccess:kIOReturnNotReady));
            }else{
                s.issue(round?Reconnect:Connect);s.attach(round,true);
                unsigned hits=0;
                auto &hook=s.w.disk.m->copyHook;
                hook=[&](const char *key){if(!strcmp(key,"UID") && ++hits==phase)replace();};
                s.probe(draft,draft?Offered:Refused,round);
                hook=nullptr;assert(hits>=phase);
            }
            ++unstable;
        });
        for(unsigned n:{0,1,2,3,4,5,6})exercise([&](Rack &q){
            Scene s(q,chosen);
            if(n==0 || n==1){
                if(n){s.issue(Inspect);s.attach(0,false);s.probe(false,Observed,0);s.detach();s.token.value=q.number("ASM061AAt");}
                q.p[s.index].m->dtChildren.clear();
                assert(s.admin(Scene::again,&s.token)==kIOReturnNotReady);
            }else{
                depart(s);
                auto &v=q.p[s.index].m->dtChildren;
                auto old=v.at(0);v.clear();
                if(n==2){
                    ++s.token.value;
                    assert(s.admin(Scene::again,&s.token)==kIOReturnNotReady);
                }else{
                    s.issue(Reconnect);
                    if(n==3){old->m->entry+=0x100000000ULL;v={old};}
                    if(n==4)q.p[s.other].m->dtChildren.clear();
                    if(n==5)q.prep038.m->props.erase("ASM040Placeholders");
                    if(n==6)q.prep038.m->props["ASM040Placeholders"]=kOSBooleanTrue;
                    s.attach(1,false);s.probe(false,Refused,1);
                }
            }
            assert(!held && !tables065);
            ++other;
        });
    }
    printf("073 continuity: %u changes, %u escaped, %u stable, %u other refusals, %u racks.\n",
           unstable,draft?unstable:0,ok,other,checks-base);
}
}
