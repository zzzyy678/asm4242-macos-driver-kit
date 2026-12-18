// Inject at the SECOND read of the remote router UID. The first host
// snapshot has finished, and no callback may publish hardware requests.
static void late061(unsigned slot){
    for(bool wrapped:{false,true})for(unsigned k=0;k<15;++k)exercise([&](Rack &q){
        Scene s(q,slot);s.issue(a::Connect);s.attach(0,wrapped);
        unsigned hits=0;
        s.w.disk.m->copyHook=[&](const char *key){
            if(std::strcmp("UID",key) || ++hits!=2)return;
            switch(k){
                case 0:invalidHost(s,71);break; // assigned window changed
                case 1:invalidHost(s,3);break;  // reverse association
                case 2:invalidHost(s,46);break; // power
                case 3:invalidHost(s,47);break; // nonempty
                case 4:invalidHost(s,45);break; // PCI busy
                case 5:invalidHost(s,84);break; // slot occupied
                case 6:invalidHost(s,17);break; // other guard
                case 7:invalidHost(s,53);break; // marker
                case 8:invalidHost(s,40);break; // operating mode
                case 9:invalidHost(s,68);break; // iterator invalidated
                case 10:s.w.lane.m->inactive=true;break;
                case 11:s.w.up.m->props["PCI Entry ID"]=kOSBooleanTrue;break;
                case 12:s.w.up.m->children.clear();break;
                case 13:s.stray.m->provider=&s.w.up;s.w.up.m->children.push_back(&s.stray);break;
                case 14:s.w.disk.m->entry+=41;break;
            }
        };
        s.w.expect(s.w.up,s.w.us,false);
        s.w.disk.m->copyHook=nullptr;
        invalidate038=false;
        assert(hits==2);++wrong;
        nowNS+=1100000000;q.tick();
        assert(q.number("ASM061AState")==a::Refused && !q.number("ASM061APort"));
    });
}
