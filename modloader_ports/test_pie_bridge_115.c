#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
static unsigned char pie_capture_active __attribute__((used));
static unsigned char pie_capture_request __attribute__((used));
static unsigned char pie_capture_toggle __attribute__((used));
static unsigned char native_pie_pressed __attribute__((used));
static uintptr_t pie_just_down __attribute__((used));
static uintptr_t pie_capture_change __attribute__((used));
static uintptr_t pie_capture_look_update __attribute__((used));
static uintptr_t pie_capture_cycle __attribute__((used));
#include "pie_right_drag_bridge_115.h"

// Jump destinations stand in for the native continuations. Return the selected
// action, or distinguish the original look-update and click-cycle continuations.
__attribute__((naked,used)) static void change(void){__asm__ volatile("movl %edx,%eax; ret");}
__attribute__((naked,used)) static void look(void){__asm__ volatile("movl $100,%eax; ret");}
__attribute__((naked,used)) static void cycle(void){__asm__ volatile("movl $101,%eax; ret");}
__attribute__((naked,used)) static void just_down(void){__asm__ volatile("movzbl native_pie_pressed(%rip),%eax; ret");}
// At the actual native patch RSP is 16-byte aligned, with shadow space.
// Preserve the caller's nonvolatile RSI and provide that exact stack contract.
__attribute__((naked,noinline)) static unsigned invoke(unsigned action __attribute__((unused)),unsigned clicks __attribute__((unused)),unsigned strafe __attribute__((unused))){
    __asm__ volatile(
        "pushq %rsi\n"
        "subq $40,%rsp\n"
        "movl %ecx,%esi\n"
        "movl %edx,%r11d\n"
        "testl %r8d,%r8d\n"
        "jnz 1f\n"
        "call pie_capture_bridge_115\n"
        "jmp 2f\n"
        "1: call pie_native_strafe_bridge_115\n"
        "2: addq $40,%rsp\n"
        "popq %rsi\n"
        "ret\n");
}
static unsigned run(unsigned current,unsigned clicks,unsigned strafe,unsigned active,unsigned request,unsigned toggle,unsigned native_pressed){
    pie_capture_active=(unsigned char)active;
    pie_capture_request=(unsigned char)request;
    pie_capture_toggle=(unsigned char)toggle;
    native_pie_pressed=(unsigned char)native_pressed;
    return invoke(current,clicks,strafe);
}
int main(void){
    pie_just_down=(uintptr_t)just_down;
    pie_capture_change=(uintptr_t)change;
    pie_capture_look_update=(uintptr_t)look;
    pie_capture_cycle=(uintptr_t)cycle;
    assert(run(4,0,1,0,0,0,0)==5);
    assert(run(4,0,0,0,0,0,1)==6);
    assert(run(4,0,0,0,0,0,0)==100);
    assert(run(4,1,0,0,0,0,0)==101);
    assert(run(4,2,0,0,0,0,0)==100); // native test uses bit zero only
    assert(run(4,0,0,1,6,0,0)==6&&!pie_capture_active&&!pie_capture_request);
    assert(run(6,0,1,1,5,0,0)==5&&!pie_capture_active);
    assert(run(5,0,0,1,5,1,0)==6); // same action toggles back to pie
    assert(run(5,0,0,1,4,1,0)==4);
    assert(run(4,1,0,1,0,0,0)==101&&!pie_capture_active);
    assert(run(4,2,1,1,0,0,0)==100&&!pie_capture_active);
    assert(invoke(4,0,1)==5); // consumed permission cannot latch
    puts("PASS: 1.16 native drag bridge: vanilla strafe/pie/cycle/look, overrides, same-action toggle, click bit and one-use gate.");
    return 0;
}
