.intel_syntax noprefix
.text
// DK2 1.15: polling is inlined, R13 is the server, R15D is the
// bounded descending iteration counter, and XMM0 already contains the
// unscaled timestep. Replace only the nine-byte MULSS at 3044f5.
.global speed_step_stub_115
speed_step_stub_115:
    pushfq
    push rax
    push rcx
    xor eax, eax
    xchg DWORD PTR [rip + speed_update_armed], eax
    test eax, eax
    je native_speed_115
    cmp r13, QWORD PTR [rip + speed_server_owner]
    jne native_speed_115
    cmp r15d, 2
    ja native_speed_115
    cmp eax, -1
    je speed_continue_115
    lea ecx, [r15 + 1]
    cmp eax, ecx
    jne native_speed_115
speed_continue_115:
    cmp DWORD PTR [rip + speed_feature_enabled], 0
    je native_speed_115
    cmp DWORD PTR [rip + speed_replaying], 0
    jne native_speed_115
    mov rcx, QWORD PTR [rip + speed_replay_slot]
    test rcx, rcx
    je native_speed_115
    cmp QWORD PTR [rcx], 0
    jne native_speed_115
    cmp DWORD PTR [r13 + 0x290], 1
    jne native_speed_115
    mov eax, r15d
    xchg DWORD PTR [rip + speed_update_armed], eax
    test DWORD PTR [r13 + 0x294], 0x20000
    jne slow_speed_115
    mulss xmm0, DWORD PTR [rip + speed_selected_factor]
    jmp speed_done_115
slow_speed_115:
    mulss xmm0, DWORD PTR [rip + speed_slow_factor]
    jmp speed_done_115
native_speed_115:
    mulss xmm0, DWORD PTR [r13 + 0x7e210]
speed_done_115:
    pop rcx
    pop rax
    popfq
    jmp QWORD PTR [rip + speed_resume]
