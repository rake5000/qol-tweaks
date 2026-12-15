.intel_syntax noprefix
.text
.global test_step_114
.global test_return_114
test_step_114:
    push r14
    push r15
    sub rsp, 40
    mov r14, rcx
    mov r15d, edx
    call speed_step_stub_114
    movaps xmm0, xmm1
    add rsp, 40
    pop r15
    pop r14
    ret
test_return_114:
    ret

.global test_step_114b
test_step_114b:
    push rdi
    sub rsp, 32
    mov rdi, rcx
    movaps xmm0, xmm1
    mov rcx, rdi
    call speed_step_stub
    add rsp, 32
    pop rdi
    ret

.global test_step_115
test_step_115:
    push r13
    push r15
    sub rsp, 40
    mov r13, rcx
    mov r15d, edx
    movaps xmm0, xmm2
    call speed_step_stub_115
    add rsp, 40
    pop r15
    pop r13
    ret
