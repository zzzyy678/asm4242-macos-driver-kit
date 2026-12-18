static void tests045(){
    using namespace FlowTest;
    const auto before=checks;
    for(auto flags:{0x80000000U,0x90000000U}){
        exercise([&](Rack &q){
            q.wake();q.tick(20);q.on(tx,flags);next(q);
            auto a=take(q).tx;
            q.advance(tx,4095);next(q);
            auto t=take(q).tx;
            assert(t.tick==a.tick+1 && t.samples==2 && t.room==4095 && t.retiredSteps==4095);
            assert(!t.waiting && !t.done && !t.software.since && q.notified[8]==1);
            q.tick(900);
            assert(q.ctl.m->flow.at(1)==t.tick && !q.ctl.m->flow.at(26));
            post(q,tx,3,5);q.advance(tx,2);next(q);
            t=take(q).tx;
            assert(t.retiredSteps==4098 && t.retiredWraps==1 && t.deviceWraps==1);
            assert(t.waiting==1 && t.unposted==2 && !t.done && t.room==4092);
            assert(q.ctl.m->txWait.at(3)==2 && q.ctl.m->txWait.at(4)==3);
            post(q,tx,5,5);q.advance(tx,4);next(q);
            auto stop=take(q).tx;
            assert(stop.deviceSteps==4100 && stop.retiredSteps==4100 && stop.waiting==1);
            post(q,tx,41,41);next(q);
            t=take(q).tx;
            assert(t.deviceSteps==4100 && t.waiting==37 && t.device.since==stop.device.since);
            assert(q.notified[8]==3 && !q.number("ASMPollInvalid"));
            q.off(tx);
        });
        exercise([&](Rack &q){
            // The first observation sets the origin, even with a synchronous callback.
            q.wake();q.tick(20);q.on(tx,flags);q.advance(tx,4095);next(q);
            auto t=take(q).tx;
            assert(t.samples==1 && !t.done && !t.retiredSteps && t.retired==4095);
            post(q,tx,4,4);q.advance(tx,4);next(q);
            t=take(q).tx;
            assert(t.retiredWraps==1 && t.retiredSteps==5 && t.deviceSteps==5);
            q.off(tx);
        });
        for(unsigned i=0;i<11;++i)exercise([&](Rack &q){
            q.wake();q.tick(20);q.on(tx,flags);next(q);
            q.advance(tx,7);
            delivery=[&](void *,int hop,bool r){
                assert(hop==8 && !r && !held);
                ++q.notified[8];
                auto &ring=q.ring[8];
                ring.put(0x4c,7U);
                switch(i){
                case 0:ring.put(0x4c,3U);break;   // partial retirement
                case 1:ring.put(0x4c,0U);break;   // none
                case 2:ring.put(0x4c,8U);break;   // beyond original device
                case 3:ring.put(0x10,&q.h);break; // changed queue
                case 4:ring.put(0x70,&q.ctl);break;
                case 5:ring.put(0x48,8U);break;
                case 6:ring.put(0x50,9U);break;
                case 7:q.off(tx);q.on(tx,flags);break;
                case 8:q.mask(tx,false);break;
                case 9:ring.put(0x4c,4096U);break;
                case 10:ring.put(0x28,uint8_t(0));break;
                }
            };
            next(q);
            const auto t=take(q).tx;
            assert(q.notified[8]==1);
            if(i==7 || i==8)assert(!t.tick);
            else{
                assert(t.done==(i?7:4) && t.retired==(i?0:3) && t.software.since==t.ns);
                assert(t.waiting==4088 && t.room==t.retired && t.samples==2);
            }
            q.off(tx);
        });
    }
    printf("045: %u TX reports including partial, replaced, disabled, wrap and hardware wait passed.\n",checks-before);
}
