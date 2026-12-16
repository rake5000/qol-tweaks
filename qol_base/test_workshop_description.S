.text
.globl workshop_test_call
workshop_test_call:
    # Construct the exact relay stack shape with an outer return sentinel.
    # Win64 args: original ID, outer caller, interface, update, description.
    push %r12
    sub $0x60,%rsp
    mov %rcx,%r12
    mov %rdx,0x58(%rsp)
    mov %r8,%rcx
    mov %r9,%rdx
    mov 0x90(%rsp),%r8
    mov (%rcx),%rax
    call workshop_description_bridge
    add $0x60,%rsp
    pop %r12
    ret
