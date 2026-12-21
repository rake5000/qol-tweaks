#ifndef R5K_PIE_RIGHT_DRAG_BRIDGE_115_H
#define R5K_PIE_RIGHT_DRAG_BRIDGE_115_H
// 1.16 keeps the previous action in ESI and the native click bit in R11B.
__attribute__((naked,used)) static void pie_capture_bridge_115(void) {
    __asm__ volatile(
        "cmpb $0, pie_capture_active(%rip)\n"
        "je 4f\n"
        "movb $0, pie_capture_active(%rip)\n"
        "movzbl pie_capture_request(%rip), %edx\n"
        "testl %edx, %edx\n"
        "jz 3f\n"
        "movb $0, pie_capture_request(%rip)\n"
        "cmpb $0, pie_capture_toggle(%rip)\n"
        "je 2f\n"
        "cmpl %esi, %edx\n"
        "jne 2f\n"
        "movl $6, %edx\n"
        "2: jmp *pie_capture_change(%rip)\n"
        "4: movl $3, %ecx\n"
        "call *pie_just_down(%rip)\n"
        "testb %al, %al\n"
        "jz 3f\n"
        "movl $6, %edx\n"
        "jmp 2b\n"
        "3: testb $1, %r11b\n"
        "jnz 5f\n"
        "jmp *pie_capture_look_update(%rip)\n"
        "5: jmp *pie_capture_cycle(%rip)\n");
}

__attribute__((naked,used)) static void pie_native_strafe_bridge_115(void) {
    __asm__ volatile(
        "cmpb $0, pie_capture_active(%rip)\n"
        "jne pie_capture_bridge_115\n"
        "movl $5, %edx\n"
        "jmp *pie_capture_change(%rip)\n");
}

#endif
