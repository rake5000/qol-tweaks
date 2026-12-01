#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
extern float test_step_114(void *server,unsigned remaining);
extern void test_return_114(void);
uintptr_t speed_replay_slot,speed_resume,speed_server_owner;
volatile long speed_update_armed,speed_replay_114;
int speed_feature_enabled=1;
float speed_selected_factor=.7f;
const float speed_slow_factor=.3f;
static void *server;
static void expect(unsigned count,float expected){
    float *native=(float*)((char*)server+0x7e210);
    float before=*native;
    assert(fabsf(test_step_114(server,count)-expected)<.00001f);
    assert(*native==before);
}
int main(void){
    server=calloc(1,0x7e220);assert(server);
    uint32_t *phase=(void*)((char*)server+0x290),*flags=(void*)((char*)server+0x294);
    float *native=(void*)((char*)server+0x7e210);
    speed_resume=(uintptr_t)test_return_114;
    speed_server_owner=(uintptr_t)server;*phase=1;*native=.42f;
    for(int i=0;i<10000;i++){
        speed_update_armed=-1;expect(2,.7f);assert(speed_update_armed==2);
        expect(1,.7f);assert(speed_update_armed==1);
        expect(0,.7f);assert(speed_update_armed==0);expect(0,.42f);
        speed_update_armed=-1;*flags=0x20000;expect(1,.3f);expect(0,.3f);*flags=0;
        speed_update_armed=-1;expect(0,.7f);expect(0,.42f);
    }
    // Never rearm a missing, incorrect, or unbounded counter.
    speed_update_armed=-1;expect(3,.42f);assert(!speed_update_armed);
    speed_update_armed=-1;expect(2,.7f);expect(2,.42f);assert(!speed_update_armed);
    speed_update_armed=-1;speed_server_owner=0;expect(0,.42f);assert(!speed_update_armed);
    speed_server_owner=(uintptr_t)server;
    speed_update_armed=-1;speed_replay_114=1;expect(0,.42f);assert(!speed_update_armed);
    speed_replay_114=0;
    speed_update_armed=-1;speed_feature_enabled=0;expect(0,.42f);assert(!speed_update_armed);
    speed_feature_enabled=1;speed_update_armed=-1;*phase=2;expect(0,.42f);
    *phase=1;speed_update_armed=-1;speed_selected_factor=3.0f;expect(0,3.0f);
    free(server);
    puts("PASS: actual 1.14 speed bridge, 10,000 bounded-loop cycles, native speed preservation, slowmo, replay, disabled, owner and counter guards.");
    return 0;
}
