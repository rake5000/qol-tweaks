.intel_syntax noprefix
.text
.global test_step_return
test_step_return:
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
