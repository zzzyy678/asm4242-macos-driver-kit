// These are synthetic IOService trees. A success here is never a mount or
// evidence of an actual remote Apple port. Values overlap the graph fixtures
// so that the decoder is tested on the exact records emitted in this test.
namespace PortsTest037 {
namespace pt=PortTrace037;
using Client=ASM4242PCIHold;
struct Model {
    Rack q;
    IOService host,root,down[2],lane[2],wrapper,remote,up;
    Client clients[2];
    OSString profile{"hold-035"};
    OSNumber zero{0},one{1},two{2},three{3},five{5},six{6},seven{7};
    OSNumber vendor{0x174c},chip{0x2428},box{0xf001},huid{0x174c000000000001ULL},uid{0x174c000000000002ULL};
    OSNumber dn{0x100101},us{0x100102};
    unsigned reads[10];
    std::vector<unsigned> writes[10];
    std::vector<unsigned long> requested;
    std::vector<uint32_t> bar;
    static void link(IOService &s,IOService &p,uint64_t id,const char *kind="IOThunderboltPort"){
        s.describe(kind,0x88);s.m->provider=&p;s.m->entry=id;
    }
    static void claim(Client &h,IOService &p,OSNumber &type,uint64_t id){
        auto &j=pt::log;
        auto before=j.count();
        SInt32 score=0;
        h.m->provider=&p;h.m->entry=id;h.m->props["Adapter Type"]=&type;
        assert(h.probe(&p,&score)==&h && score==16384);
        assert(before==j.count() && !h.m->publications && h.m->counters.empty());
        nowNS+=100;
        assert(h.start(&p) && h.m->publications==1);
        assert(h.m->counters.at("ASMPCIHoldActive")==type.value);
    }
    Model(){
        q.controller.m->entry=4294968375ULL;
        q.h.m->props["ASMPCIProfile"]=&profile;
        q.wake();q.tick();
        assert(q.phase()==Phase::Live && !q.number("ASM037PortClaimed") &&
            !q.number("ASM037PortPublished") && !q.number("ASM037PortOverflow") &&
            !q.number("ASM037PortHistoryLost") && q.ctl.m->portHistory.empty());
        before();
        link(host,q.controller,4294970464ULL);
        link(root,host,4294970465ULL,"IOThunderboltSwitchUSB4");
        host.m->props={{"Port Number",&five},{"Adapter Type",&two}};
        root.m->props={{"Vendor ID",&vendor},{"Device ID",&chip},{"Depth",&zero},{"UID",&huid},
            {"Route String",&zero},{"Upstream Port Number",&five}};
        for(unsigned i=0;i<2;++i){
            link(down[i],root,4294970471ULL+i);
            link(lane[i],root,4294970467ULL+2*i);
            down[i].m->props={{"Port Number",i?&seven:&six},{"Adapter Type",&dn},
                {"Vendor ID",&vendor},{"Device ID",&chip}};
            lane[i].m->props={{"Adapter Type",&one},{"Port Number",i?&three:&one}};
            claim(clients[i],down[i],dn,4294970479ULL+i*2);
        }
        assert(pt::log.count()==2 && pt::log.prefix(2)==2);
        assert(q.ctl.m->portHistory.empty());
        for(unsigned i=0;i<2;++i){
            auto v=pt::log.rows[i].value;
            assert(v[pt::Flags]==103 && v[pt::Host]==v[pt::Switch] && v[pt::Host]==root.m->entry);
            assert(v[pt::Controller]==q.controller.m->entry && v[pt::Port]==6+i && !v[pt::LaneEntry]);
        }
        unchanged();
    }
    void prepare(unsigned socket,unsigned off,bool wrapped){
        assert(socket==1 || socket==2);
        auto &p=lane[socket-1];
        link(wrapper,p,10004+off);
        wrapper.m->props={{"Adapter Type",&one},{"Port Number",&one}};
        link(remote,wrapped?wrapper:p,10005+off,"IOThunderboltSwitchUSB4");
        remote.m->props={{"Vendor ID",&vendor},{"Device ID",&box},{"UID",&uid},{"Depth",&one},
            {"Route String",socket==1?&one:&three},{"Upstream Port Number",&one}};
        link(up,remote,10008+off);
        up.m->props={{"Port Number",&three},{"Adapter Type",&us},{"Vendor ID",&vendor},{"Device ID",&box}};
    }
    void before(){
        for(unsigned i=0;i<10;++i){
            auto p=q.fabric.dev[i];reads[i]=p->reads;writes[i]=p->writes;
        }
        requested=requests;
        bar.assign(std::begin(q.mem.words),std::end(q.mem.words));
    }
    void unchanged(){
        assert(requested==requests &&
               !std::memcmp(bar.data(),q.mem.words,sizeof(q.mem.words)));
        for(unsigned i=0;i<10;++i){
            auto p=q.fabric.dev[i];assert(p->reads==reads[i] && p->writes==writes[i]);
        }
        for(OSObject *p:std::vector<OSObject *>{&host,&root,&down[0],&down[1],&lane[0],&lane[1],&wrapper,&remote,
                &up,&clients[0],&clients[1],&zero,&one,&two,&three,&five,&six,&seven,&vendor,&chip,&box,
                &huid,&uid,&dn,&us,&profile})assert(p->m->refs==1);
        assert(q.h.m->refs==2 && q.n.m->refs==2 && q.controller.m->refs==2);
        assert(q.phase()==Phase::Live && !q.number("ASMPollFault") && !held);
    }
    void report(){
        unchanged();
        const auto visible=pt::log.count();
        q.tick(1000);before();unchanged();
        assert(q.number("ASM037PortClaimed")==visible);
        assert(q.ctl.m->portHistory.size()==q.number("ASM037PortPublished")*pt::Width);
    }
    void save(const char *base,const char *name,unsigned n){
        assert(!q.number("ASM037PortHistoryLost") && !q.number("ASM037PortOverflow") &&
            q.number("ASM037PortClaimed")==n && q.number("ASM037PortPublished")==n);
        if(base){
            auto str=std::string(base)+"/ports-"+name+".bin";
            auto f=std::fopen(str.c_str(),"wbx");
            assert(f && std::fwrite(q.ctl.m->portHistory.data(),sizeof(pt::Row),n,f)==n && !std::fclose(f));
        }
        // Two independent post-publication observations fit here in the
        // user-space test. Do not manipulate the recorded kernel timestamps.
        unchanged();q.tick(3000);before();unchanged();
        assert(q.number("ASM037PortPublished")==n && !q.number("ASM037PortHistoryLost"));
    }
};
static void sequence(const char *base,unsigned socket,bool wrapped){
    auto machine=std::make_unique<Model>();
    auto &m=*machine;auto &j=pt::log;
    auto label=std::to_string(socket)+(wrapped?"-wrapper":"-direct");
    m.report();m.save(base,(label+"-empty").c_str(),2);
    for(unsigned k=0;k<2;++k){
        unsigned i=2+2*k;
        m.prepare(socket,k*100,wrapped);
        Client c;
        m.claim(c,m.up,m.us,10009+100*k);
        const auto start=j.rows[i].value;
        assert(start[pt::Flags]==(wrapped?127:111) && start[pt::UID]==m.uid.value);
        assert(start[pt::Lane]==socket*2-1 && start[pt::LaneEntry]==m.lane[socket-1].m->entry);
        assert(start[pt::Route]==socket*2-1 && start[pt::Controller]==m.q.controller.m->entry);
        assert(m.q.ctl.m->portHistory.size()==i*pt::Width);
        m.report();m.save(base,(label+(k?"-again":"-first")).c_str(),i+1);
        // During termination the provider and all of its ancestors may be gone.
        c.m->inactive=true;c.m->provider=nullptr;
        m.up.m->inactive=true;m.up.m->provider=nullptr;m.up.m->entry=0;
        c.stop(&m.up);
        const auto end=j.rows[i+1].value;
        assert(end[pt::Flags]==i+1 && end[pt::Time]>start[pt::Time] &&
            end[pt::Provider]==start[pt::Provider] && end[pt::Client]==start[pt::Client]);
        m.up.m->inactive=false;
        m.report();m.save(base,(label+(k?"-end":"-removed")).c_str(),i+2);
    }
    for(unsigned i=0;i<2;++i)m.clients[i].stop(&m.down[i]);
    m.report();m.save(base,(label+"-host-stop").c_str(),8);
}
static void partial(){
    for(unsigned mode=0;mode<11;++mode){
        auto machine=std::make_unique<Model>();
        auto &m=*machine;auto &j=pt::log;
        m.prepare(2,0,true);
        Client c;
        switch(mode){
        case 0:m.remote.m->props.erase("UID");break;
        case 1:m.remote.m->props["UID"]=&m.profile;break;
        case 2:m.root.m->props.erase("Depth");break;
        case 3:m.wrapper.m->props["Port Number"]=&m.six;break;
        case 4:m.remote.m->name="OtherRouter";break;
        case 5:m.remote.m->copyHook=[&](const char *s){
            if(!std::strcmp(s,"UID"))m.up.m->inactive=true;};break;
        case 6:m.up.m->copyHook=[&](const char *s){
            if(!std::strcmp(s,"Port Number"))m.up.m->provider=nullptr;};break;
        case 7:m.up.m->copyHook=[&](const char *s){
            if(!std::strcmp(s,"Device ID"))c.m->provider=nullptr;};break;
        case 8:m.remote.m->copyHook=[&](const char *s){
            if(!std::strcmp(s,"Depth"))m.remote.m->otherParent=&m.six;};break;
        case 9:m.lane[1].m->props.erase("Port Number");break;
        case 10:m.remote.m->copyHook=[&](const char *s){
            if(!std::strcmp(s,"Depth"))c.stop(&m.up);};break;
        }
        m.claim(c,m.up,m.us,10009);
        assert(j.count()==3);
        auto v=j.rows[2].value;
        if(mode<=1)assert(v[pt::UID]==pt::missing);
        else if(mode==5 || mode==7)assert(!(v[pt::Flags]&pt::SameProvider));
        else if(mode==9)assert(v[pt::Lane]==pt::missing);
        else if(mode==10)assert(j.corrupt());
        else assert(!(v[pt::Flags]&pt::Manager));
        if(mode!=10)c.stop(&m.up);
        m.report();assert(m.q.number("ASM037PortHistoryLost")==unsigned(mode==10));
    }
}
static void faults(){
    {
        auto machine=std::make_unique<Model>();
        auto &m=*machine;auto &q=m.q;
        q.ctl.m->losePortHistory=true;
        m.report();
        assert(q.number("ASM037PortHistoryLost")==1 && !q.number("ASM037PortPublished"));
        q.ctl.m->losePortHistory=false;
        m.report();
        assert(q.number("ASM037PortHistoryLost")==1 && q.number("ASM037PortPublished")==2);
    }
    for(auto key:{"ASM037PortClaimed","ASM037PortPublished","ASM037PortOverflow","ASM037PortHistoryLost"}){
        auto machine=std::make_unique<Model>();
        auto &m=*machine;
        m.q.ctl.m->loseNumber=key;m.q.tick(15);
        m.q.ctl.m->loseNumber.clear();m.before();m.report();
        assert(m.q.number("ASM037PortHistoryLost")==1);
    }
    {
        auto machine=std::make_unique<Model>();
        auto &m=*machine;
        m.prepare(1,0,false);
        Client c;
        m.q.ctl.m->historyHook=[&](){m.claim(c,m.up,m.us,10009);};
        m.report();
        assert(m.q.number("ASM037PortPublished")==2 && pt::log.count()==3);
        m.q.ctl.m->historyHook=nullptr;m.report();
        assert(m.q.number("ASM037PortPublished")==3);
        c.stop(&m.up);m.report();assert(m.q.number("ASM037PortPublished")==4);
    }
    {
        auto machine=std::make_unique<Model>();
        auto &m=*machine;
        for(unsigned i=0;i<14;++i){
            m.prepare(2,100*i,false);Client c;m.claim(c,m.up,m.us,10009+i*100);c.stop(&m.up);
        }
        m.report();
        assert(m.q.number("ASM037PortPublished")==pt::limit && m.q.number("ASM037PortOverflow")==1);
        assert(pt::log.count()==pt::limit && pt::log.corrupt());
    }
}
}
static void ports037(const char *base){
    using namespace PortsTest037;
    for(auto label:{"ASMPollWake035","ASMPollWake036"}){
        Rack q;q.cold();q.d.m->props.clear();q.d.m->props[label]=kOSBooleanTrue;
        assert(q.ctl.setProperties(&q.d)==kIOReturnBadArgument && requests.empty() &&
            q.pci.writes.empty() && !q.pci.mappings);
    }
    for(unsigned socket:{1,2})for(bool wrapped:{false,true})sequence(base,socket,wrapped);
    partial();faults();
    printf("037: two ports x two predicted shapes x two synthetic connections. 11 incomplete traces, 7 publication/overflow cases. No added PCI, BAR or power operations.\n");
}
