#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
extern void test_step_return(void);
extern float test_step_115(void *server,unsigned remaining,float timestep);
uintptr_t speed_replay_slot,speed_resume,speed_server_owner;
volatile long speed_update_armed,speed_replaying;
int speed_feature_enabled=1;
float speed_selected_factor=.7f;
const float speed_slow_factor=.3f;
static void *server;
int main(void){
    server=calloc(1,0x7e220);assert(server);
    uint32_t *phase=(void*)((char*)server+0x290),*flags=(void*)((char*)server+0x294);
    float *native=(void*)((char*)server+0x7e210);
    speed_resume=(uintptr_t)test_step_return;
    *native=.42f;
    // 116: real R13/R15D/XMM0 bridge, live replay slot and bounded ownership.
    uintptr_t replay_stream=0;
    speed_replay_slot=(uintptr_t)&replay_stream;speed_replaying=0;
    speed_feature_enabled=1;speed_server_owner=(uintptr_t)server;*phase=1;*flags=0;
    for(int i=0;i<10000;i++){
        speed_update_armed=-1;
        assert(fabsf(test_step_115(server,2,100.f)-70.f)<.0001f&&speed_update_armed==2);
        assert(fabsf(test_step_115(server,1,100.f)-70.f)<.0001f&&speed_update_armed==1);
        assert(fabsf(test_step_115(server,0,100.f)-70.f)<.0001f&&!speed_update_armed);
        assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f);
        speed_update_armed=-1;*flags=0x20000;
        assert(fabsf(test_step_115(server,1,100.f)-30.f)<.0001f&&speed_update_armed==1);
        *flags=0;assert(fabsf(test_step_115(server,0,100.f)-70.f)<.0001f&&!speed_update_armed);
        assert(*native==.42f);
    }
    speed_update_armed=-1;replay_stream=1;
    assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f&&!speed_update_armed);
    replay_stream=0;speed_replaying=1;speed_update_armed=-1;
    assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f&&!speed_update_armed);
    speed_replaying=0;speed_update_armed=-1;*phase=2;
    assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f&&!speed_update_armed);
    *phase=1;speed_update_armed=-1;speed_feature_enabled=0;
    assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f&&!speed_update_armed);
    speed_feature_enabled=1;speed_update_armed=-1;speed_server_owner=0;
    assert(fabsf(test_step_115(server,0,100.f)-42.f)<.0001f&&!speed_update_armed);
    speed_server_owner=(uintptr_t)server;speed_update_armed=-1;
    assert(fabsf(test_step_115(server,3,100.f)-42.f)<.0001f&&!speed_update_armed);
    speed_update_armed=-1;
    assert(fabsf(test_step_115(server,2,100.f)-70.f)<.0001f&&speed_update_armed==2);
    assert(fabsf(test_step_115(server,2,100.f)-42.f)<.0001f&&!speed_update_armed);
    puts("PASS: actual 116 R13 timestep bridge, 10,000 bounded-loop cycles, native speed, replay, slowmo, owner, state and counter guards.");
    free(server);
    return 0;
}
