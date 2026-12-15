// Entered by a jump at GameServer::Update's timestep multiplication.
// xmm0 already contains the unscaled timestep; rbx is the server.
// Preserve all registers except the intended xmm0 result, plus flags.
.intel_syntax noprefix
.text
#ifdef R5K_QOL_UI
// Both builds copy their server pointer into rcx immediately before the patch.
#define SERVER rcx
#else
#define SERVER rbx
#endif
.global speed_step_stub
speed_step_stub:
    pushfq
    push rax
#ifdef R5K_QOL_NATIVE
    // Consume the permission exactly once. If the loader deactivates QOL,
    // its Update hook stops rearming us, even if no post callback can run.
    xor eax, eax
    xchg DWORD PTR [rip + speed_update_armed], eax
    test eax, eax
    je native_speed
    cmp DWORD PTR [rip + speed_feature_enabled], 0
    je native_speed
#endif
    cmp DWORD PTR [SERVER + 0x290], 1
    jne native_speed
    mov rax, QWORD PTR [rip + speed_replay_slot]
#ifdef R5K_QOL_UI
    test rax, rax
    je check_slow_motion
#endif
    cmp QWORD PTR [rax], 0
    jne native_speed
check_slow_motion:
    test DWORD PTR [SERVER + 0x294], 0x20000
    jne slow_speed
    mulss xmm0, DWORD PTR [rip + speed_selected_factor]
    jmp speed_done
slow_speed:
    mulss xmm0, DWORD PTR [rip + speed_slow_factor]
    jmp speed_done
native_speed:
    mulss xmm0, DWORD PTR [SERVER + 0x7e210]
speed_done:
    pop rax
    popfq
    jmp QWORD PTR [rip + speed_resume]

#if defined(R5K_QOL_NATIVE) && defined(R5K_QOL_UI)
// DK2 1.14 loads the game-speed multiplier into XMM1, with R14 holding
// the server and R15D counting remaining iterations after decrement.
// Preserve flags and all other registers; vanilla MOVSS also clears the
// upper lanes of XMM1. No mutation of the native game-speed field.
.global speed_step_stub_114
speed_step_stub_114:
    pushfq
    push rax
    push rcx
    xor eax, eax
    xchg DWORD PTR [rip + speed_update_armed], eax
    test eax, eax
    je native_speed_114
    cmp r14, QWORD PTR [rip + speed_server_owner]
    jne native_speed_114
    cmp r15d, 2
    ja native_speed_114
    cmp eax, -1
    je speed_continue_114
    lea ecx, [r15 + 1]
    cmp eax, ecx
    jne native_speed_114
speed_continue_114:
    cmp DWORD PTR [rip + speed_feature_enabled], 0
    je native_speed_114
    cmp DWORD PTR [rip + speed_replay_114], 0
    jne native_speed_114
    mov eax, r15d
    xchg DWORD PTR [rip + speed_update_armed], eax
    cmp DWORD PTR [r14 + 0x290], 1
    jne native_speed_114
    test DWORD PTR [r14 + 0x294], 0x20000
    jne slow_speed_114
    movss xmm1, DWORD PTR [rip + speed_selected_factor]
    jmp speed_done_114
slow_speed_114:
    movss xmm1, DWORD PTR [rip + speed_slow_factor]
    jmp speed_done_114
native_speed_114:
    movss xmm1, DWORD PTR [r14 + 0x7e210]
speed_done_114:
    pop rcx
    pop rax
    popfq
    jmp QWORD PTR [rip + speed_resume]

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
    cmp DWORD PTR [rip + speed_replay_114], 0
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
#endif
