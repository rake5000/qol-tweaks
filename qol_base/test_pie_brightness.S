.text
.globl pie_test_fade_115
pie_test_fade_115:
    push %r14
    push %rsi
    sub $72,%rsp
    movups %xmm9,32(%rsp)
    movups %xmm14,48(%rsp)
    lea .Lpie_test_done_115(%rip),%rax
    mov %rax,pie_brightness_resume(%rip)
    mov %ecx,%r14d
    xor %esi,%esi
    movaps %xmm1,%xmm4
    mov $0x3f800000,%eax
    movd %eax,%xmm14
    movaps %xmm14,%xmm1
    mov $0x3f4ccccd,%eax
    movd %eax,%xmm0
    xorps %xmm9,%xmm9
    stc
    call pie_brightness_bridge_115
    jnc .Lpie_test_failed_115
    cmp $1,%esi
    jne .Lpie_test_failed_115
    movaps %xmm9,%xmm0
    jmp .Lpie_test_restore_115
.Lpie_test_failed_115:
    mov $0xbf800000,%eax
    movd %eax,%xmm0
.Lpie_test_restore_115:
    movups 48(%rsp),%xmm14
    movups 32(%rsp),%xmm9
    add $72,%rsp
    pop %rsi
    pop %r14
    ret
.Lpie_test_done_115:
    ret
