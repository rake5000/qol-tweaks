.text
.globl pie_test_fade_115
pie_test_fade_115:
    push %r14
    push %r12
    sub $72,%rsp
    movups %xmm10,32(%rsp)
    movups %xmm14,48(%rsp)
    lea .Lpie_test_done_115(%rip),%rax
    mov %rax,pie_brightness_resume(%rip)
    mov %ecx,%r14d
    xor %r12d,%r12d
    movaps %xmm1,%xmm4
    mov $0x3f800000,%eax
    movd %eax,%xmm14
    movaps %xmm14,%xmm1
    mov $0x3f4ccccd,%eax
    movd %eax,%xmm0
    xorps %xmm10,%xmm10
    stc
    call pie_brightness_bridge_115
    jnc .Lpie_test_failed_115
    cmp $1,%r12d
    jne .Lpie_test_failed_115
    movaps %xmm10,%xmm0
    jmp .Lpie_test_restore_115
.Lpie_test_failed_115:
    mov $0xbf800000,%eax
    movd %eax,%xmm0
.Lpie_test_restore_115:
    movups 48(%rsp),%xmm14
    movups 32(%rsp),%xmm10
    add $72,%rsp
    pop %r12
    pop %r14
    ret
.Lpie_test_done_115:
    ret
