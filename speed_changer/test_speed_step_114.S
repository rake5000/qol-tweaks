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
