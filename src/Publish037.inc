    // Only the gated periodic report publishes. Never acquire the controller
    // gate inside a client start/stop callback. A failed copy is retried at
    // the next normal report; the diagnostic loss flag remains sticky.
    unsigned portPrefix=0;
    bool portPublishing=false,portLoss=false;
    __attribute__((noinline)) void publishPorts037(){
        if(!wl || !wl->inGate() || portPublishing || stopping || isInactive())return;
        portPublishing=true;
        auto &history=PortTrace037::log;
        const unsigned count=history.count();
        const unsigned complete=history.prefix(count);
        if(complete>portPrefix){
            if(setProperty("ASM037PortHistory",static_cast<void *>(history.rows),
                           unsigned(sizeof(PortTrace037::Row))*complete))portPrefix=complete;
            else portLoss=true;
        }
        if(!setProperty("ASM037PortOverflow",uint64_t(history.lost()),64))portLoss=true;
        if(!setProperty("ASM037PortClaimed",uint64_t(count),64))portLoss=true;
        if(!setProperty("ASM037PortPublished",uint64_t(portPrefix),64))portLoss=true;
        if(!setProperty("ASM037PortHistoryLost",uint64_t(portLoss || history.corrupt()),64))
            portLoss=true;
        portPublishing=false;
    }
