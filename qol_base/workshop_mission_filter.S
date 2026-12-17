.text
# At both interior sites preserve flags, volatile integer and SIMD
# registers, and the native stack. Nonvolatile registers are preserved
# by the Windows x64 helper ABI. Align dynamically and reserve home space.
.macro mf_save
    pushfq
    push %rax
    push %rcx
    push %rdx
    push %r8
    push %r9
    push %r10
    push %r11
    mov %rsp,%r11
    and $-16,%rsp
    sub $144,%rsp
    mov %r11,128(%rsp)
    stmxcsr 136(%rsp)
    movdqu %xmm0,32(%rsp)
    movdqu %xmm1,48(%rsp)
    movdqu %xmm2,64(%rsp)
    movdqu %xmm3,80(%rsp)
    movdqu %xmm4,96(%rsp)
    movdqu %xmm5,112(%rsp)
.endm
.macro mf_restore
    movdqu 32(%rsp),%xmm0
    movdqu 48(%rsp),%xmm1
    movdqu 64(%rsp),%xmm2
    movdqu 80(%rsp),%xmm3
    movdqu 96(%rsp),%xmm4
    movdqu 112(%rsp),%xmm5
    ldmxcsr 136(%rsp)
    mov 128(%rsp),%rsp
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdx
    pop %rcx
    pop %rax
    popfq
.endm

.globl mf_predicate_bridge
mf_predicate_bridge:
    mf_save
    mov %rbx,%rcx
    call mf_exclude
    test %al,%al
    jnz .Lmf_reject
    mf_restore
    mov 0x9c(%rbx),%eax
    jmp *mf_predicate_resume(%rip)
.Lmf_reject:
    mf_restore
    jmp *mf_predicate_reject(%rip)

.globl mf_open_bridge
mf_open_bridge:
    mf_save
    mov %r13,%rcx
    mov %r14,%rdx
    call mf_open
    test %al,%al
    jnz .Lmf_force
    mf_restore
    mov 0x3e0(%rax),%rdx
    jmp *mf_open_resume(%rip)
.Lmf_force:
    mf_restore
    mov 0x3e0(%rax),%rdx
    test %rdx,%rdx
    jz .Lmf_empty
    cmpb $0,(%rdx)
    jne .Lmf_call
.Lmf_empty:
    xor %edx,%edx
.Lmf_call:
    jmp *mf_open_force(%rip)
