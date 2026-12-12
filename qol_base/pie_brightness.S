.text
.globl pie_brightness_bridge
pie_brightness_bridge:
maxss %xmm1,%xmm11
pushfq
cmp $17,%ebx
je pie_brightness_store
cmpb $0,pie_full_brightness(%rip)
jne pie_brightness_done
pie_brightness_store:
movss %xmm11,0x218(%rbp)
pie_brightness_done:
popfq
jmp *pie_brightness_resume(%rip)

.globl pie_brightness_bridge_113
pie_brightness_bridge_113:
    xorps %xmm12,%xmm12
    divss %xmm1,%xmm0
    minss %xmm0,%xmm2
    pushfq
    cmp $17,%edi
    je .Lpie_native_brightness_113
    cmpb $0,pie_full_brightness(%rip)
    je .Lpie_native_brightness_113
    movss %xmm11,%xmm12
    jmp .Lpie_brightness_done_113
.Lpie_native_brightness_113:
    maxss %xmm2,%xmm12
.Lpie_brightness_done_113:
    popfq
    jmp *pie_brightness_resume(%rip)

.globl pie_brightness_bridge_114_b
pie_brightness_bridge_114_b:
    xorps %xmm11,%xmm11
    push %rax
    mov pie_brightness_divisor_114_b(%rip),%rax
    divss (%rax),%xmm0
    pop %rax
    minss %xmm0,%xmm2
    pushfq
    cmp $17,%edi
    je .Lpie_native_brightness_114_b
    cmpb $0,pie_full_brightness(%rip)
    je .Lpie_native_brightness_114_b
    movss %xmm10,%xmm11
    jmp .Lpie_brightness_done_114_b
.Lpie_native_brightness_114_b:
    maxss %xmm2,%xmm11
.Lpie_brightness_done_114_b:
    popfq
    jmp *pie_brightness_resume(%rip)
