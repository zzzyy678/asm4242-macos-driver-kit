// Extra user-space exercise for the sealed 0.3.6 image. Used only by test_route037.sh.
static void wakeBudget037(){
    for(unsigned mode=0;mode<3;++mode){
        Rack q;
        if(mode==0){
            q.wake();
            q.tick();
        }else{
            q.arm();
            assert(q.number("ASM036BudgetAccepted")==4);
            q.h.setPowerState(0,&q.h);q.pci.m->power=0;q.pci.desired=2;q.tick(9);
            q.h.earlyWake();
            pmCallback=[&](unsigned long n){
                if(n!=3)return;
                if(mode==2)q.tick();
                q.n.put(0xc0,uint8_t(1));q.n.put(0xc4,3U);q.n.put(0xcc,paths);q.n.put(0xd0,2U);
                q.n.put(0xb0,q.manager);q.n.put(0xb8,q.manager+1);
                q.on({0});q.on({paths});
            };
            q.h.setPowerState(3,&q.h);
            q.pci.m->power=2;q.tick(7);
        }
        assert(q.phase()==Phase::Live && !q.number("ASMPollFault") && q.number("ASMPollAccessible"));
        assert(q.number("ASM036BudgetAccepted")==8 && q.number("ASM036BudgetChecks")==8);
        assert(q.number("ASM036BudgetReason")==0 && q.number("ASM036NHIBar")==0xa4600004);
        assert(q.number("ASM036BudgetRoot")==q.fabric.dev[0]->m->entry);
        assert(q.number("ASM036BudgetSwitch")==q.fabric.dev[3]->m->entry);
        assert(q.number("ASM036BudgetP0")==q.p[0].m->entry && q.number("ASM036BudgetP1")==q.p[1].m->entry);
        assert(q.number("ASM036BudgetUSB")==q.fabric.dev[8]->m->entry);
        assert(q.number("ASM036BudgetNHI")==q.pci.m->entry);
        if(mode!=0){q.off({0});q.off({paths});}
        q.h.setPowerState(0,&q.h);q.tick();
        assert(q.phase()==Phase::Ended && q.fault()==Fault::None);
        assert(q.number("ASM036BudgetAccepted")==8 && !q.number("ASMPCIRetained"));
    }
    printf("037 replay: 3 independent 036 wake orders; 4 accepted at arm and 8 at live, 6 published identities consistent.\n");
}
