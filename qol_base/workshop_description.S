.text
.globl workshop_description_bridge
workshop_description_bridge:
    # CALL added eight bytes; outer UGC_BeginUpdate return is at rsp+60h.
    # R12 is the original ID only for the verified Mods caller.
    cmpb $0,workshop_preserve_description(%rip)
    je .Lworkshop_native
    mov workshop_mod_return(%rip),%r11
    cmp %r11,0x60(%rsp)
    jne .Lworkshop_native
    test %r12,%r12
    jz .Lworkshop_native
    ret
.Lworkshop_native:
    jmp *0x178(%rax)
