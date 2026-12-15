.text
.globl pie_test_fade_113
pie_test_fade_113:
    push %rdi
    sub $64,%rsp
    movups %xmm11,32(%rsp)
    movups %xmm12,48(%rsp)
    lea .Lpie_test_fade_done(%rip),%rax
    mov %rax,pie_brightness_resume(%rip)
    mov %ecx,%edi
    mov $0x3f800000,%eax
    movd %eax,%xmm11
    movaps %xmm11,%xmm1
    movaps %xmm11,%xmm2
    mov $0x3f000000,%eax
    movd %eax,%xmm0
    call pie_brightness_bridge_113
    movaps %xmm12,%xmm0
    movups 48(%rsp),%xmm12
    movups 32(%rsp),%xmm11
    add $64,%rsp
    pop %rdi
    ret
.Lpie_test_fade_done:
    ret

.globl pie_test_fade_114_b
pie_test_fade_114_b:
    push %rdi
    sub $64,%rsp
    movups %xmm10,32(%rsp)
    movups %xmm11,48(%rsp)
    lea .Lpie_test_fade_done_114_b(%rip),%rax
    mov %rax,pie_brightness_resume(%rip)
    mov %ecx,%edi
    mov $0x3f800000,%eax
    movd %eax,%xmm10
    movaps %xmm10,%xmm2
    movaps %xmm10,%xmm0
    call pie_brightness_bridge_114_b
    movaps %xmm11,%xmm0
    movups 48(%rsp),%xmm11
    movups 32(%rsp),%xmm10
    add $64,%rsp
    pop %rdi
    ret
.Lpie_test_fade_done_114_b:
    ret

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
