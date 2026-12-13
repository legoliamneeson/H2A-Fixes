.intel_syntax noprefix
.text
.extern mss_resolve_fwd
.extern g_fwd_ptrs
.globl Fwd_AIL_3D_distance_factor
Fwd_AIL_3D_distance_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 0]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 0
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_3D_doppler_factor
Fwd_AIL_3D_doppler_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 8]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 1
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_3D_rolloff_factor
Fwd_AIL_3D_rolloff_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 16]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 2
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_IO_thread_handle
Fwd_AIL_IO_thread_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 24]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 3
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_MMX_available
Fwd_AIL_MMX_available:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 32]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 4
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_WAV_file_write
Fwd_AIL_WAV_file_write:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 40]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 5
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_WAV_info
Fwd_AIL_WAV_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 48]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 6
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_WAV_marker_by_index
Fwd_AIL_WAV_marker_by_index:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 56]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 7
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_WAV_marker_by_name
Fwd_AIL_WAV_marker_by_name:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 64]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 8
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_WAV_marker_count
Fwd_AIL_WAV_marker_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 72]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 9
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_active_sample_count
Fwd_AIL_active_sample_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 80]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 10
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_apply_environment_event_step
Fwd_AIL_add_apply_environment_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 88]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 11
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_cache_sounds_event_step
Fwd_AIL_add_cache_sounds_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 96]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 12
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_clear_state_event_step
Fwd_AIL_add_clear_state_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 104]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 13
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_comment_event_step
Fwd_AIL_add_comment_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 112]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 14
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_control_sounds_event_step
Fwd_AIL_add_control_sounds_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 120]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 15
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_enable_limit_event_step
Fwd_AIL_add_enable_limit_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 128]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 16
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_exec_event_event_step
Fwd_AIL_add_exec_event_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 136]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 17
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_move_var_event_step
Fwd_AIL_add_move_var_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 144]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 18
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_persist_preset_event_step
Fwd_AIL_add_persist_preset_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 152]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 19
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_ramp_event_step
Fwd_AIL_add_ramp_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 160]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 20
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_set_lfo_event_step
Fwd_AIL_add_set_lfo_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 168]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 21
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_setblend_event_step
Fwd_AIL_add_setblend_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 176]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 22
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_sound_limit_event_step
Fwd_AIL_add_sound_limit_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 184]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 23
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_start_sound_event_step
Fwd_AIL_add_start_sound_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 192]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 24
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_add_uncache_sounds_event_step
Fwd_AIL_add_uncache_sounds_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 200]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 25
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_apply_environment_preset
Fwd_AIL_apply_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 208]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 26
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_apply_raw_environment_preset
Fwd_AIL_apply_raw_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 216]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 27
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_apply_raw_sound_preset
Fwd_AIL_apply_raw_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 224]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 28
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_apply_sound_preset
Fwd_AIL_apply_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 232]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 29
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_auto_service_stream
Fwd_AIL_auto_service_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 240]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 30
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_background
Fwd_AIL_background:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 248]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 31
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_background_CPU_percent
Fwd_AIL_background_CPU_percent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 256]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 32
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_bus_sample_handle
Fwd_AIL_bus_sample_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 264]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 33
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_close_event
Fwd_AIL_close_event:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 272]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 34
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_close_filter
Fwd_AIL_close_filter:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 280]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 35
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_close_input
Fwd_AIL_close_input:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 288]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 36
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_close_soundbank
Fwd_AIL_close_soundbank:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 296]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 37
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_close_stream
Fwd_AIL_close_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 304]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 38
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_configure_logging
Fwd_AIL_configure_logging:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 312]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 39
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_create_event
Fwd_AIL_create_event:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 320]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 40
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_debug
Fwd_AIL_debug:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 328]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 41
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_debug_log
Fwd_AIL_debug_log:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 336]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 42
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_decompress_ADPCM
Fwd_AIL_decompress_ADPCM:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 344]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 43
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_decompress_ASI
Fwd_AIL_decompress_ASI:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 352]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 44
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_CPU_percent
Fwd_AIL_digital_CPU_percent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 360]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 45
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_configuration
Fwd_AIL_digital_configuration:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 368]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 46
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_driver_processor
Fwd_AIL_digital_driver_processor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 376]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 47
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_handle_reacquire
Fwd_AIL_digital_handle_reacquire:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 384]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 48
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_handle_release
Fwd_AIL_digital_handle_release:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 392]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 49
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_latency
Fwd_AIL_digital_latency:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 400]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 50
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_master_reverb
Fwd_AIL_digital_master_reverb:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 408]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 51
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_master_reverb_levels
Fwd_AIL_digital_master_reverb_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 416]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 52
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_master_volume_level
Fwd_AIL_digital_master_volume_level:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 424]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 53
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_mixed_samples
Fwd_AIL_digital_mixed_samples:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 432]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 54
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_digital_output_filter
Fwd_AIL_digital_output_filter:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 440]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 55
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_end_fade_sample
Fwd_AIL_end_fade_sample:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 448]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 56
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_end_sample_group
Fwd_AIL_end_sample_group:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 456]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 57
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_buffer
Fwd_AIL_enqueue_event_buffer:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 464]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 58
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_cancel
Fwd_AIL_enqueue_event_cancel:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 472]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 59
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_context
Fwd_AIL_enqueue_event_context:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 480]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 60
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_end_named
Fwd_AIL_enqueue_event_end_named:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 488]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 61
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_filter
Fwd_AIL_enqueue_event_filter:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 496]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 62
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_position
Fwd_AIL_enqueue_event_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 504]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 63
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_selection
Fwd_AIL_enqueue_event_selection:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 512]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 64
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_start
Fwd_AIL_enqueue_event_start:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 520]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 65
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_variablef
Fwd_AIL_enqueue_event_variablef:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 528]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 66
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enqueue_event_velocity
Fwd_AIL_enqueue_event_velocity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 536]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 67
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_environment_presets
Fwd_AIL_enumerate_environment_presets:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 544]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 68
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_events
Fwd_AIL_enumerate_events:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 552]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 69
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_filter_properties
Fwd_AIL_enumerate_filter_properties:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 560]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 70
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_filter_sample_properties
Fwd_AIL_enumerate_filter_sample_properties:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 568]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 71
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_filters
Fwd_AIL_enumerate_filters:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 576]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 72
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_output_filter_driver_properties
Fwd_AIL_enumerate_output_filter_driver_properties:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 584]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 73
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_output_filter_sample_properties
Fwd_AIL_enumerate_output_filter_sample_properties:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 592]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 74
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_sample_stage_properties
Fwd_AIL_enumerate_sample_stage_properties:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 600]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 75
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_sound_assets
Fwd_AIL_enumerate_sound_assets:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 608]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 76
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_enumerate_sound_presets
Fwd_AIL_enumerate_sound_presets:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 616]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 77
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_event_system_command_queue_remaining
Fwd_AIL_event_system_command_queue_remaining:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 624]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 78
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_callbacks
Fwd_AIL_file_callbacks:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 632]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 79
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_error
Fwd_AIL_file_error:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 640]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 80
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_read
Fwd_AIL_file_read:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 648]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 81
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_read_info
Fwd_AIL_file_read_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 656]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 82
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_size
Fwd_AIL_file_size:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 664]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 83
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_size_info
Fwd_AIL_file_size_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 672]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 84
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_type
Fwd_AIL_file_type:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 680]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 85
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_type_named
Fwd_AIL_file_type_named:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 688]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 86
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_file_write
Fwd_AIL_file_write:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 696]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 87
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_filter_property
Fwd_AIL_filter_property:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 704]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 88
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_find_environment_preset
Fwd_AIL_find_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 712]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 89
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_find_filter
Fwd_AIL_find_filter:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 720]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 90
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_find_marker_in_list
Fwd_AIL_find_marker_in_list:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 728]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 91
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_find_sound_preset
Fwd_AIL_find_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 736]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 92
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_free_all_busses
Fwd_AIL_free_all_busses:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 744]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 93
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_event_contents
Fwd_AIL_get_event_contents:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 752]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 94
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_input_info
Fwd_AIL_get_input_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 760]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 95
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_marker_list
Fwd_AIL_get_marker_list:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 768]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 96
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_preference
Fwd_AIL_get_preference:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 776]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 97
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_soundbank_filename
Fwd_AIL_get_soundbank_filename:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 784]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 98
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_soundbank_mem_usage
Fwd_AIL_get_soundbank_mem_usage:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 792]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 99
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_soundbank_name
Fwd_AIL_get_soundbank_name:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 800]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 100
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_time
Fwd_AIL_get_time:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 808]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 101
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_get_timer_highest_delay
Fwd_AIL_get_timer_highest_delay:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 816]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 102
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_indent
Fwd_AIL_indent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 824]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 103
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_init_sample
Fwd_AIL_init_sample:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 832]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 104
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_last_error
Fwd_AIL_last_error:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 840]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 105
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_listener_3D_orientation
Fwd_AIL_listener_3D_orientation:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 848]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 106
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_listener_3D_position
Fwd_AIL_listener_3D_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 856]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 107
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_listener_3D_velocity
Fwd_AIL_listener_3D_velocity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 864]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 108
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_listener_relative_receiver_array
Fwd_AIL_listener_relative_receiver_array:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 872]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 109
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_load_sample_buffer
Fwd_AIL_load_sample_buffer:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 880]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 110
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_lock_mutex
Fwd_AIL_lock_mutex:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 888]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 111
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_alloc_lock
Fwd_AIL_mem_alloc_lock:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 896]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 112
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_alloc_lock_info
Fwd_AIL_mem_alloc_lock_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 904]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 113
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_close
Fwd_AIL_mem_close:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 912]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 114
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_create
Fwd_AIL_mem_create:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 920]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 115
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_create_from_existing
Fwd_AIL_mem_create_from_existing:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 928]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 116
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_error
Fwd_AIL_mem_error:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 936]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 117
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_free_lock
Fwd_AIL_mem_free_lock:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 944]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 118
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_open
Fwd_AIL_mem_open:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 952]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 119
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_pos
Fwd_AIL_mem_pos:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 960]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 120
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_printc
Fwd_AIL_mem_printc:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 968]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 121
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_printf
Fwd_AIL_mem_printf:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 976]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 122
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_prints
Fwd_AIL_mem_prints:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 984]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 123
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_read
Fwd_AIL_mem_read:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 992]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 124
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_seek
Fwd_AIL_mem_seek:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1000]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 125
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_size
Fwd_AIL_mem_size:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1008]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 126
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_use_free
Fwd_AIL_mem_use_free:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1016]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 127
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_use_malloc
Fwd_AIL_mem_use_malloc:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1024]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 128
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_mem_write
Fwd_AIL_mem_write:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1032]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 129
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_minimum_sample_buffer_size
Fwd_AIL_minimum_sample_buffer_size:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1040]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 130
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_ms_count
Fwd_AIL_ms_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1048]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 131
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_ms_count64
Fwd_AIL_ms_count64:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1056]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 132
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_ms_to_time
Fwd_AIL_ms_to_time:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1064]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 133
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_next_event_step
Fwd_AIL_next_event_step:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1072]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 134
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_open_filter
Fwd_AIL_open_filter:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1080]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 135
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_open_input
Fwd_AIL_open_input:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1088]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 136
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_open_soundbank
Fwd_AIL_open_soundbank:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1096]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 137
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_open_stream
Fwd_AIL_open_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1104]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 138
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_output_filter_driver_property
Fwd_AIL_output_filter_driver_property:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1112]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 139
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_pause_stream
Fwd_AIL_pause_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1120]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 140
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_platform_property
Fwd_AIL_platform_property:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1128]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 141
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_pop_system_state
Fwd_AIL_pop_system_state:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1136]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 142
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_primary_digital_driver
Fwd_AIL_primary_digital_driver:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1144]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 143
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_process_digital_audio
Fwd_AIL_process_digital_audio:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1152]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 144
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_push_system_state
Fwd_AIL_push_system_state:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1160]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 145
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_EOB_callback
Fwd_AIL_register_EOB_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1168]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 146
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_EOS_callback
Fwd_AIL_register_EOS_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1176]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 147
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_SOB_callback
Fwd_AIL_register_SOB_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1184]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 148
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_falloff_function_callback
Fwd_AIL_register_falloff_function_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1192]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 149
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_mix_callback
Fwd_AIL_register_mix_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1200]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 150
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_stream_callback
Fwd_AIL_register_stream_callback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1208]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 151
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_register_timer
Fwd_AIL_register_timer:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1216]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 152
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_release_all_timers
Fwd_AIL_release_all_timers:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1224]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 153
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_release_timer_handle
Fwd_AIL_release_timer_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1232]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 154
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_request_EOB_ASI_reset
Fwd_AIL_request_EOB_ASI_reset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1240]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 155
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_resolve_raw_environment_preset
Fwd_AIL_resolve_raw_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1248]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 156
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_resolve_raw_sound_preset
Fwd_AIL_resolve_raw_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1256]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 157
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_resume_sample
Fwd_AIL_resume_sample:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1264]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 158
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_resume_sample_group
Fwd_AIL_resume_sample_group:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1272]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 159
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_room_type
Fwd_AIL_room_type:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1280]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 160
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_3D_cone
Fwd_AIL_sample_3D_cone:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1288]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 161
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_3D_distances
Fwd_AIL_sample_3D_distances:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1296]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 162
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_3D_orientation
Fwd_AIL_sample_3D_orientation:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1304]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 163
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_3D_position
Fwd_AIL_sample_3D_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1312]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 164
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_3D_velocity
Fwd_AIL_sample_3D_velocity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1320]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 165
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_51_volume_levels
Fwd_AIL_sample_51_volume_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1328]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 166
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_51_volume_pan
Fwd_AIL_sample_51_volume_pan:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1336]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 167
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_buffer_available
Fwd_AIL_sample_buffer_available:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1344]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 168
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_buffer_count
Fwd_AIL_sample_buffer_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1352]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 169
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_buffer_info
Fwd_AIL_sample_buffer_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1360]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 170
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_bus
Fwd_AIL_sample_bus:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1368]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 171
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_channel_count
Fwd_AIL_sample_channel_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1376]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 172
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_channel_levels
Fwd_AIL_sample_channel_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1384]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 173
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_exclusion
Fwd_AIL_sample_exclusion:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1392]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 174
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_granularity
Fwd_AIL_sample_granularity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1400]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 175
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_id
Fwd_AIL_sample_id:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1408]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 176
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_level_mask
Fwd_AIL_sample_level_mask:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1416]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 177
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_loaded_len
Fwd_AIL_sample_loaded_len:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1424]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 178
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_loop_block
Fwd_AIL_sample_loop_block:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1432]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 179
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_loop_count
Fwd_AIL_sample_loop_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1440]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 180
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_low_pass_cut_off
Fwd_AIL_sample_low_pass_cut_off:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1448]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 181
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_mixed_ms
Fwd_AIL_sample_mixed_ms:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1456]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 182
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_ms_lookup
Fwd_AIL_sample_ms_lookup:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1464]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 183
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_ms_position
Fwd_AIL_sample_ms_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1472]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 184
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_obstruction
Fwd_AIL_sample_obstruction:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1480]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 185
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_occlusion
Fwd_AIL_sample_occlusion:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1488]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 186
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_output_levels
Fwd_AIL_sample_output_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1496]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 187
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_playback_delay
Fwd_AIL_sample_playback_delay:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1504]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 188
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_playback_rate
Fwd_AIL_sample_playback_rate:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1512]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 189
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_playback_rate_factor
Fwd_AIL_sample_playback_rate_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1520]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 190
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_position
Fwd_AIL_sample_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1528]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 191
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_processor
Fwd_AIL_sample_processor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1536]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 192
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_reverb_levels
Fwd_AIL_sample_reverb_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1544]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 193
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_schedule_time
Fwd_AIL_sample_schedule_time:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1552]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 194
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_speaker_scale_factors
Fwd_AIL_sample_speaker_scale_factors:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1560]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 195
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_stage_property
Fwd_AIL_sample_stage_property:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1568]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 196
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_status
Fwd_AIL_sample_status:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1576]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 197
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_user_data
Fwd_AIL_sample_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1584]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 198
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_volume_levels
Fwd_AIL_sample_volume_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1592]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 199
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sample_volume_pan
Fwd_AIL_sample_volume_pan:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1600]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 200
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_schedule_start_sample
Fwd_AIL_schedule_start_sample:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1608]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 201
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_serve
Fwd_AIL_serve:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1616]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 202
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_service_stream
Fwd_AIL_service_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1624]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 203
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_3D_distance_factor
Fwd_AIL_set_3D_distance_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1632]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 204
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_3D_doppler_factor
Fwd_AIL_set_3D_doppler_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1640]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 205
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_async_callbacks
Fwd_AIL_set_async_callbacks:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1648]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 206
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_digital_driver_processor
Fwd_AIL_set_digital_driver_processor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1656]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 207
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_error
Fwd_AIL_set_error:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1664]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 208
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_event_sample_functions
Fwd_AIL_set_event_sample_functions:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1672]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 209
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_event_settings
Fwd_AIL_set_event_settings:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1680]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 210
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_file_callbacks
Fwd_AIL_set_file_callbacks:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1688]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 211
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_input_state
Fwd_AIL_set_input_state:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1696]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 212
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_listener_3D_velocity
Fwd_AIL_set_listener_3D_velocity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1704]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 213
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_listener_3D_velocity_vector
Fwd_AIL_set_listener_3D_velocity_vector:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1712]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 214
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_listener_relative_receiver_array
Fwd_AIL_set_listener_relative_receiver_array:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1720]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 215
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_named_sample_file
Fwd_AIL_set_named_sample_file:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1728]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 216
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_cone
Fwd_AIL_set_sample_3D_cone:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1736]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 217
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_exclusion_falloff
Fwd_AIL_set_sample_3D_exclusion_falloff:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1744]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 218
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_lowpass_falloff
Fwd_AIL_set_sample_3D_lowpass_falloff:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1752]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 219
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_orientation
Fwd_AIL_set_sample_3D_orientation:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1760]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 220
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_position_segments
Fwd_AIL_set_sample_3D_position_segments:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1768]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 221
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_spread_falloff
Fwd_AIL_set_sample_3D_spread_falloff:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1776]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 222
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_velocity
Fwd_AIL_set_sample_3D_velocity:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1784]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 223
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_velocity_vector
Fwd_AIL_set_sample_3D_velocity_vector:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1792]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 224
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_3D_volume_falloff
Fwd_AIL_set_sample_3D_volume_falloff:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1800]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 225
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_address
Fwd_AIL_set_sample_address:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1808]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 226
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_adpcm_block_size
Fwd_AIL_set_sample_adpcm_block_size:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1816]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 227
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_buffer_count
Fwd_AIL_set_sample_buffer_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1824]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 228
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_bus
Fwd_AIL_set_sample_bus:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1832]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 229
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_exclusion
Fwd_AIL_set_sample_exclusion:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1840]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 230
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_file
Fwd_AIL_set_sample_file:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1848]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 231
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_id
Fwd_AIL_set_sample_id:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1856]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 232
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_info
Fwd_AIL_set_sample_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1864]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 233
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_level_mask
Fwd_AIL_set_sample_level_mask:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1872]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 234
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_loop_block
Fwd_AIL_set_sample_loop_block:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1880]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 235
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_loop_count
Fwd_AIL_set_sample_loop_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1888]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 236
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_loop_samples
Fwd_AIL_set_sample_loop_samples:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1896]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 237
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_low_pass_cut_off
Fwd_AIL_set_sample_low_pass_cut_off:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1904]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 238
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_ms_position
Fwd_AIL_set_sample_ms_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1912]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 239
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_obstruction
Fwd_AIL_set_sample_obstruction:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1920]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 240
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_occlusion
Fwd_AIL_set_sample_occlusion:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1928]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 241
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_playback_delay
Fwd_AIL_set_sample_playback_delay:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1936]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 242
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_playback_rate
Fwd_AIL_set_sample_playback_rate:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1944]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 243
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_playback_rate_factor
Fwd_AIL_set_sample_playback_rate_factor:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1952]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 244
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_position
Fwd_AIL_set_sample_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1960]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 245
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_sample_user_data
Fwd_AIL_set_sample_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1968]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 246
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_speaker_reverb_levels
Fwd_AIL_set_speaker_reverb_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1976]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 247
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_stream_loop_block
Fwd_AIL_set_stream_loop_block:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1984]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 248
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_stream_loop_count
Fwd_AIL_set_stream_loop_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 1992]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 249
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_stream_ms_position
Fwd_AIL_set_stream_ms_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2000]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 250
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_stream_position
Fwd_AIL_set_stream_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2008]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 251
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_stream_user_data
Fwd_AIL_set_stream_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2016]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 252
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_timer_frequency
Fwd_AIL_set_timer_frequency:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2024]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 253
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_timer_period
Fwd_AIL_set_timer_period:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2032]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 254
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_set_timer_user
Fwd_AIL_set_timer_user:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2040]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 255
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_size_processed_digital_audio
Fwd_AIL_size_processed_digital_audio:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2048]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 256
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sleep
Fwd_AIL_sleep:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2056]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 257
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sound_asset_info
Fwd_AIL_sound_asset_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2064]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 258
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_speaker_configuration
Fwd_AIL_speaker_configuration:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2072]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 259
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_speaker_reverb_levels
Fwd_AIL_speaker_reverb_levels:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2080]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 260
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sprintf
Fwd_AIL_sprintf:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2088]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 261
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_start_all_timers
Fwd_AIL_start_all_timers:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2096]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 262
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_start_sample_group
Fwd_AIL_start_sample_group:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2104]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 263
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_start_stream
Fwd_AIL_start_stream:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2112]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 264
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_start_timer
Fwd_AIL_start_timer:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2120]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 265
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stop_all_timers
Fwd_AIL_stop_all_timers:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2128]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 266
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stop_sample
Fwd_AIL_stop_sample:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2136]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 267
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stop_sample_group
Fwd_AIL_stop_sample_group:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2144]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 268
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stop_timer
Fwd_AIL_stop_timer:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2152]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 269
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_filled_percent
Fwd_AIL_stream_filled_percent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2160]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 270
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_info
Fwd_AIL_stream_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2168]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 271
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_loop_count
Fwd_AIL_stream_loop_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2176]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 272
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_ms_position
Fwd_AIL_stream_ms_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2184]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 273
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_position
Fwd_AIL_stream_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2192]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 274
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_sample_handle
Fwd_AIL_stream_sample_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2200]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 275
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_status
Fwd_AIL_stream_status:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2208]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 276
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stream_user_data
Fwd_AIL_stream_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2216]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 277
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_stricmp
Fwd_AIL_stricmp:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2224]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 278
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_strnicmp
Fwd_AIL_strnicmp:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2232]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 279
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_sys_debug
Fwd_AIL_sys_debug:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2240]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 280
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_system_state_level
Fwd_AIL_system_state_level:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2248]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 281
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_time_to_ms
Fwd_AIL_time_to_ms:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2256]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 282
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_timer_thread_handle
Fwd_AIL_timer_thread_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2264]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 283
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_unapply_environment_preset
Fwd_AIL_unapply_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2272]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 284
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_unapply_raw_environment_preset
Fwd_AIL_unapply_raw_environment_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2280]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 285
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_unapply_raw_sound_preset
Fwd_AIL_unapply_raw_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2288]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 286
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_unapply_sound_preset
Fwd_AIL_unapply_sound_preset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2296]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 287
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_unlock_mutex
Fwd_AIL_unlock_mutex:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2304]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 288
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_update_listener_3D_position
Fwd_AIL_update_listener_3D_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2312]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 289
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_update_sample_3D_position
Fwd_AIL_update_sample_3D_position:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2320]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 290
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_us_count
Fwd_AIL_us_count:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2328]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 291
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_AIL_us_count64
Fwd_AIL_us_count64:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2336]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 292
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MIX_RIB_MAIN
Fwd_MIX_RIB_MAIN:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2344]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 293
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MSS_alloc_info
Fwd_MSS_alloc_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2352]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 294
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MSS_free_info
Fwd_MSS_free_info:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2360]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 295
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAddEventSystem
Fwd_MilesAddEventSystem:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2368]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 296
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAddSoundBank
Fwd_MilesAddSoundBank:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2376]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 297
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncFileCancel
Fwd_MilesAsyncFileCancel:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2384]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 298
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncFileRead
Fwd_MilesAsyncFileRead:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2392]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 299
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncFileStatus
Fwd_MilesAsyncFileStatus:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2400]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 300
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncSetPaused
Fwd_MilesAsyncSetPaused:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2408]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 301
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncShutdown
Fwd_MilesAsyncShutdown:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2416]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 302
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesAsyncStartup
Fwd_MilesAsyncStartup:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2424]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 303
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesBeginEventQueueProcessing
Fwd_MilesBeginEventQueueProcessing:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2432]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 304
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesClearEventQueue
Fwd_MilesClearEventQueue:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2440]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 305
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesCompleteEventQueueProcessing
Fwd_MilesCompleteEventQueueProcessing:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2448]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 306
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEnqueueEvent
Fwd_MilesEnqueueEvent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2456]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 307
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEnqueueEventByName
Fwd_MilesEnqueueEventByName:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2464]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 308
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEnqueueEventContext
Fwd_MilesEnqueueEventContext:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2472]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 309
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEnumeratePresetPersists
Fwd_MilesEnumeratePresetPersists:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2480]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 310
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEnumerateSoundInstances
Fwd_MilesEnumerateSoundInstances:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2488]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 311
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesEventSetAuditionFunctions
Fwd_MilesEventSetAuditionFunctions:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2496]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 312
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesFindEvent
Fwd_MilesFindEvent:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2504]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 313
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesGetBankFunctions
Fwd_MilesGetBankFunctions:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2512]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 314
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesGetEventLength
Fwd_MilesGetEventLength:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2520]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 315
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesGetEventSystemState
Fwd_MilesGetEventSystemState:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2528]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 316
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesGetVarF
Fwd_MilesGetVarF:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2536]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 317
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesGetVarI
Fwd_MilesGetVarI:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2544]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 318
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesPauseSoundInstances
Fwd_MilesPauseSoundInstances:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2552]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 319
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesRegisterRand
Fwd_MilesRegisterRand:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2560]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 320
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesReleaseSoundBank
Fwd_MilesReleaseSoundBank:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2568]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 321
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesRequeueAsyncs
Fwd_MilesRequeueAsyncs:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2576]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 322
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesResumeSoundInstances
Fwd_MilesResumeSoundInstances:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2584]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 323
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetBankFunctions
Fwd_MilesSetBankFunctions:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2592]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 324
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetEventErrorCallback
Fwd_MilesSetEventErrorCallback:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2600]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 325
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetSoundLabelLimits
Fwd_MilesSetSoundLabelLimits:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2608]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 326
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetSoundStartOffset
Fwd_MilesSetSoundStartOffset:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2616]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 327
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetVarF
Fwd_MilesSetVarF:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2624]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 328
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesSetVarI
Fwd_MilesSetVarI:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2632]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 329
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesShutdownEventSystem
Fwd_MilesShutdownEventSystem:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2640]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 330
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesStartSoundInstance
Fwd_MilesStartSoundInstance:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2648]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 331
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesStartupEventSystem
Fwd_MilesStartupEventSystem:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2656]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 332
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesStopSoundInstances
Fwd_MilesStopSoundInstances:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2664]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 333
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesTextDumpEventSystem
Fwd_MilesTextDumpEventSystem:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2672]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 334
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesUseTelemetry
Fwd_MilesUseTelemetry:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2680]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 335
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_MilesUseTmLite
Fwd_MilesUseTmLite:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2688]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 336
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_alloc_provider_handle
Fwd_RIB_alloc_provider_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2696]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 337
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_enumerate_interface
Fwd_RIB_enumerate_interface:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2704]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 338
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_enumerate_providers
Fwd_RIB_enumerate_providers:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2712]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 339
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_error
Fwd_RIB_error:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2720]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 340
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_find_file_dec_provider
Fwd_RIB_find_file_dec_provider:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2728]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 341
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_find_file_provider
Fwd_RIB_find_file_provider:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2736]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 342
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_find_files_provider
Fwd_RIB_find_files_provider:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2744]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 343
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_find_provider
Fwd_RIB_find_provider:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2752]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 344
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_free_provider_handle
Fwd_RIB_free_provider_handle:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2760]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 345
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_free_provider_library
Fwd_RIB_free_provider_library:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2768]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 346
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_load_application_providers
Fwd_RIB_load_application_providers:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2776]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 347
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_load_provider_library
Fwd_RIB_load_provider_library:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2784]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 348
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_load_static_provider_library
Fwd_RIB_load_static_provider_library:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2792]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 349
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_provider_system_data
Fwd_RIB_provider_system_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2800]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 350
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_provider_user_data
Fwd_RIB_provider_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2808]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 351
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_register_interface
Fwd_RIB_register_interface:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2816]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 352
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_request_interface
Fwd_RIB_request_interface:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2824]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 353
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_request_interface_entry
Fwd_RIB_request_interface_entry:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2832]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 354
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_set_provider_system_data
Fwd_RIB_set_provider_system_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2840]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 355
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_set_provider_user_data
Fwd_RIB_set_provider_user_data:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2848]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 356
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_type_string
Fwd_RIB_type_string:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2856]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 357
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
.globl Fwd_RIB_unregister_interface
Fwd_RIB_unregister_interface:
    mov rax, QWORD PTR [rip + g_fwd_ptrs + 2864]
    test rax, rax
    jz 1f
    jmp rax
1:
    push rcx
    push rdx
    push r8
    push r9
    sub rsp, 104
    movups [rsp+32], xmm0
    movups [rsp+48], xmm1
    movups [rsp+64], xmm2
    movups [rsp+80], xmm3
    mov ecx, 358
    call mss_resolve_fwd
    movups xmm3, [rsp+80]
    movups xmm2, [rsp+64]
    movups xmm1, [rsp+48]
    movups xmm0, [rsp+32]
    add rsp, 104
    pop r9
    pop r8
    pop rdx
    pop rcx
    jmp rax
