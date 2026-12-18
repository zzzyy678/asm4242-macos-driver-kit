static void tests044(){
    using namespace FlowTest;
    const Key tx8{8},rx8{paths+8};
    struct Device {
        uint32_t opts=0,cp=0,pdf=0x2000c,fail=0;
        std::vector<unsigned> writes;
        void write(unsigned o,uint32_t v){
            const Key k{paths+8};
            if(o==k.desc()+8){assert(!opts && !v);cp=0;return;}
            assert(o==k.option());
            writes.push_back(v);opts=v;
        }
        uint32_t read(unsigned o){
            const Key k{paths+8};
            if(o==k.desc()+8)return cp;
            if(o==k.option()+4)return pdf;
            assert(o==k.option());
            if(opts && writes.size()==fail)return ~0U;
            return opts;
        }
    };
    for(unsigned mode=0;mode<11;++mode){
        Device dev{};
        Access io{};
        assert(io.begin(9,control|tx8.flag()|rx8.flag()));
        auto &r=io.ch[rx8.bit],&t=io.ch[tx8.bit];
        r.low=t.low=0x2000;r.size=t.size=4096;r.stage=t.stage=3;
        r.lifetime=t.lifetime=1;t.options=0x90000000;
        io.record.starts=1;
        io.record.tx={1,8,1,t.options,t.options,0,0};
        if(mode==1 || mode==2)dev.fail=mode;
        if(mode==3)dev.cp=~0U;
        if(mode==4)dev.pdf=~0U;
        if(mode==5)dev.opts=~0U;
        if(mode==6)dev.pdf=0x20004;
        if(mode==7)dev.cp=r.published=17;
        if(mode==8)++r.lifetime;
        if(mode==9)t.txWrites=1;
        if(mode==10)t.size=31;
        constexpr unsigned request=0x90008000;
        const bool fail=mode>=1 && mode<=5;
        assert(io.write(dev,rx8.option(),request)==!fail);
        assert(io.record.failures==fail && io.record.completed==(!mode));
        assert(io.record.attempts==(mode<=2));
        if(!mode)assert((dev.writes==std::vector<unsigned>{enable,request}));
        if(mode>=6)assert((dev.writes==std::vector<unsigned>{request}));
        if(fail){
            assert(dev.writes.size()==(mode<=2?mode:0));
            assert(!io.request(0,1U<<rx8.bit));
            assert(!io.write(dev,rx8.desc()+8,23) && r.clearPending);
        }
        assert(!io.write(dev,rx8.option(),request));
        dev.cp=0;dev.fail=0;
        assert(io.write(dev,rx8.option(),0));
        assert(!r.clearPending && !r.running() && io.record.resets==1);
    }
    printf("044: first paired RX8, fallback, intermediate/final readback and closed-ring recovery passed.\n");
}
