#ifndef RAKE5000_SPEED_GATE_H
#define RAKE5000_SPEED_GATE_H
volatile LONG speed_update_armed;
// In 1.16 polling is inlined into the bounded (max three normal steps)
// server loop. A managed Update callback grants a bounded permission.
// The bridge consumes it and can only rearm the next descending counter.
uintptr_t speed_server_owner;
volatile LONG speed_replaying=1;
static int speed_gate_pre(DK2ML_Regs *regs,void *user){
    (void)user;
    InterlockedExchange(&speed_update_armed,0);
    speed_server_owner=(uintptr_t)DK2ML_Arg(regs,0);
    if(speed_server_owner&&native_enabled&&installed&&!rejected&&!speed_replaying&&
       !native_api->IsReplaying())
        InterlockedExchange(&speed_update_armed,-1);
    return DK2ML_CALL_ORIGINAL;
}
static void speed_gate_post(DK2ML_Regs *regs,void *user){
    (void)regs;(void)user;
    InterlockedExchange(&speed_update_armed,0);
    speed_server_owner=0;
}
#endif
