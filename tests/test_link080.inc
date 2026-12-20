static void tests080(){
    using Sample=ASM4242PCIHold::Sample080;
    IOPCIDevice bridge;
    bridge.m->props["IOPCITunnelL1Enable"]=kOSBooleanTrue;
    for(unsigned u=0;u<65536;u++){
        auto v=uint16_t(u);
        Sample a{v,0x1011,0,0},b{0xc10,v,0,0},c{0xc10,0x1011,v,0},d{0xc10,0x1011,0,v};
        const bool standard=u==0xc00 || u==0xc10;
        const bool allowed=standard || u==0xc02 || u==0xc12;
        assert(Scope038::linkControl048(&bridge,0,v,true)==allowed);
        assert(Scope038::linkControl048(&bridge,1,v,false)==standard);
        assert(Scope038::linkControl048(nullptr,1,v,true)==standard);
        assert(a.enabled()==(u&~0x10u));assert(b.idle()==(u==0x1011));
        assert(c.idle()==(!u));assert(d.idle()==(!(u&0x8003)));
    }
    for(unsigned slot:{1,2})for(unsigned t=0;t<29;++t)exercise([&](Rack &q){
        q.h.m->props["ASMAutoDual078"]=kOSBooleanTrue;
        q.h.m->props["ASMLink080"]=kOSBooleanTrue;
        PeerTest061::Scene s(q,slot);
        auto &w=s.w;auto &p=q.p[s.index];auto &other=q.p[s.other];
        p.config[8]=0x06040001;p.config[0x70]=1;p.config[0x80]=16;
        p.config[0x82]=0x162;p.config[0x8c]=Scope038::board053[4+s.index].link;
        p.config[0x94]=0x40060;p.config[0x90]=0xc10;
        s.attach(0,false);w.expect(w.up,w.us,true);s.detach();
        assert(p.writes.empty());
        if(t!=1)p.m->dtChildren.clear();
        s.attach(1,true);
        unsigned seq=0;
        switch(t){
        case 0:case 1:break;
        case 2:p.config[0x90]=0xc00;break;
        case 3:p.config[0x90]=0xc50;break;
        case 4:p.config[0x92]=0x3011;break;
        case 5:p.config[0x9a]=0x108;break;
        case 6:p.config[0x9a]=0x40;break;
        case 7:p.config[0x74]=3;break;
        case 8:p.config[0]=0xffffffff;break;
        case 9:p.config[8]=0;break;
        case 10:p.config[0x80]=0;break;
        case 11:p.config[0x8c]^=1;break;
        case 12:p.config[0x94]=0;break;
        case 13:w.disk.m->props["UID"]=&w.host;break;
        case 14:q.bridge[s.other].m->children.push_back(&w.disk);break;
        case 15:q.h.m->props.erase("ASMLink080");break;
        case 16:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==2)p.config[0x9a]=8;};break;
        case 17:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==3)p.config[0x90]=0xffff;};break;
        case 18:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==3)q.h.dual078.close();};break;
        case 19:p.onWrite=[&](uint16_t){p.config[0x90]=0xc10;};break;
        case 20:p.config[0x92]=0x1811;break;
        case 21:p.m->props["IOPCIOnline"]=kOSBooleanTrue;break;
        case 23:s.put(w.disk,"UID",w.peer.value^1);break;
        case 24:s.put(w.root,"UID",w.host.value+10);break;
        case 25:s.put(w.disk,"Device ID",0xf123);s.put(w.up,"Device ID",0xf123);break;
        case 26:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==1)s.put(w.disk,"UID",w.peer.value^1);};break;
        case 27:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==1){
            s.put(w.disk,"Device ID",0xf123);s.put(w.up,"Device ID",0xf123);}};break;
        case 28:s.put(w.disk,"Device Vendor ID",3);s.put(w.disk,"Device Model ID",4);
                s.put(w.disk,"Device Model Revision",2);break;
        case 22:p.onRead080=[&](unsigned k){if(k==0x90 && ++seq==1)w.disk.m->props["UID"]=&w.host;};break;
        }
        w.expect(w.up,w.us,t<=2 || t==15);
        s.detach();
        assert(other.writes.empty() && p.writes.size()==(t==0||t==19?1u:0u));
        if(t==0){
            q.tick();assert(q.number("ASM080Writes")==1 && q.number("ASM080Result")==5);
            assert(q.number("ASM080Port")==slot && q.number("ASM080Before")==0xc10 && q.number("ASM080After")==0xc00);
            s.attach(2,false);w.expect(w.up,w.us,true);s.detach();
            assert(p.writes.size()==1);
            p.config[0x90]=0xc10;s.attach(3,false);w.expect(w.up,w.us,true);s.detach();
            assert(p.writes.size()==2);
        }
        p.onWrite={};p.onRead080={};
    });
    printf("080: 262144 control, link, slot and PM inputs, 58 dual-port fixtures including late close and readback failure.\n");
}
