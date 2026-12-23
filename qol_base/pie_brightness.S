.text
.globl pie_brightness_bridge_115
pie_brightness_bridge_115:
    mov $1,%r12d
    divss %xmm0,%xmm4
    minss %xmm4,%xmm1
    maxss %xmm1,%xmm10
    pushfq
    cmp $17,%r14d
    je .Lpie_done_115
    cmpb $0,pie_full_brightness(%rip)
    je .Lpie_done_115
    movss %xmm14,%xmm10
.Lpie_done_115:
    popfq
    jmp *pie_brightness_resume(%rip)
