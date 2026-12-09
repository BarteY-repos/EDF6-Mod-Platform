.extern g_edf6ml_exec_scope_commit70c3_return
.extern g_edf6ml_exec_scope_commit708a_return
.intel_syntax noprefix
.text
.extern g_edf6ml_exec_scope_cell_addr
.extern edf6mlSessionObserveLobbyOwner
.extern g_edf6ml_session_owner_helper
.extern g_edf6ml_session_owner_return
.extern g_edf6ml_session_usersync_return
.extern g_edf6ml_session_missionmgr_global_addr
.extern g_edf6ml_session_map_valid
.extern g_edf6ml_session_map_host_slot
.extern g_edf6ml_session_map_local_slot
.extern g_edf6ml_session_host_owned
.extern g_edf6ml_session_pending_host_slot
.extern g_edf6ml_session_missionstart_return
.extern edf6mlSessionCanEnterState4

# Canonical owner call-site replacement at EDF+0x12BDF22.
# The native call itself is replayed, r13 receives the exact owner PUID as in
# shipping code, and C++ only copies the textual PUID before control resumes.
.globl ASMedf6mlSessionOwnerObserve
.def ASMedf6mlSessionOwnerObserve; .scl 2; .type 32; .endef
ASMedf6mlSessionOwnerObserve:
    lea rcx, [rbp+0x2e0]
    call QWORD PTR [rip+g_edf6ml_session_owner_helper]
    mov r13, rax
    mov rcx, rax
    call edf6mlSessionObserveLobbyOwner
    mov rax, r13
    jmp QWORD PTR [rip+g_edf6ml_session_owner_return]

# Canonical UserSync active-pack publication replacement at EDF+0x79155C.
# Keep the native register footprint (RAX/ECX); do not call any C++ from
# this register-sensitive seam. The host publishes its own physical slot.
# The client MUST NOT publish an unrelated MP00 when E6MS is pending.
# The separate HUiRoom state-4 gate fails closed if a custom slot was pending.
.globl ASMedf6mlSessionUserSyncCommit
.def ASMedf6mlSessionUserSyncCommit; .scl 2; .type 32; .endef
ASMedf6mlSessionUserSyncCommit:
    mov ecx, DWORD PTR [rsp+0x54]
    cmp ecx, 3
    jge .Lusersync_custom
    # Do not clear a previously pending custom request here: a transient
    # MP00/MP01 update must not disarm the final state-4 safety gate.
    jmp .Lusersync_publish
.Lusersync_custom:
    # Host owns physical slot identity; host has no client-side translation.
    cmp DWORD PTR [rip+g_edf6ml_session_host_owned], 0
    jne .Lusersync_host
    mov DWORD PTR [rip+g_edf6ml_session_pending_host_slot], ecx
    cmp DWORD PTR [rip+g_edf6ml_session_map_valid], 0
    je .Lusersync_defer
    cmp ecx, DWORD PTR [rip+g_edf6ml_session_map_host_slot]
    jne .Lusersync_defer
    mov ecx, DWORD PTR [rip+g_edf6ml_session_map_local_slot]
    cmp ecx, 3
    jl .Lusersync_defer
    jmp .Lusersync_publish
.Lusersync_host:
    mov DWORD PTR [rip+g_edf6ml_session_pending_host_slot], -1
    jmp .Lusersync_publish
.Lusersync_defer:
    # Preserve existing MissionMgr slot. NEVER synthesize MP00 here.
    # The state-4 gate prevents an unmatched custom mission from starting.
    jmp QWORD PTR [rip+g_edf6ml_session_usersync_return]
.Lusersync_publish:
    mov rax, QWORD PTR [rip+g_edf6ml_session_missionmgr_global_addr]
    mov rax, QWORD PTR [rax]
    mov DWORD PTR [rax+0x14fd0], ecx
    # Mirror the exact value actually committed. Preserve FLAGS/RDX because the
    # native overwritten MOV sequence changed neither.
    pushfq
    push rdx
    mov rdx, QWORD PTR [rip+g_edf6ml_exec_scope_cell_addr]
    test rdx, rdx
    je .Lusersync_scope_done
    mov DWORD PTR [rdx], ecx
.Lusersync_scope_done:
    pop rdx
    popfq
    jmp QWORD PTR [rip+g_edf6ml_session_usersync_return]

# HUiRoom::MissionStart state callback at EDF+0x904810, 14-byte prologue.
# If state != 4, replay exactly; if state == 4, consult session admission.
# On failed E6MS, return WITHOUT invoking the native local mission commit.
# This is an explicit fail-stop (user must rejoin/recreate lobby), not an
# unverified automatic retry/replay of native MissionStart or MissionWait.
.globl ASMedf6mlSessionMissionStartGate
.def ASMedf6mlSessionMissionStartGate; .scl 2; .type 32; .endef
ASMedf6mlSessionMissionStartGate:
    mov eax, DWORD PTR [rdx]
    cmp eax, 4
    jne .Lmissionstart_replay
    # Win64 entry: rsp % 16 = 8; reserve shadow, align and save all volatiles.
    sub rsp, 0xc8
    mov QWORD PTR [rsp+0x20], rcx
    mov QWORD PTR [rsp+0x28], rdx
    mov QWORD PTR [rsp+0x30], r8
    mov QWORD PTR [rsp+0x38], r9
    mov QWORD PTR [rsp+0x40], rax
    mov QWORD PTR [rsp+0x48], r10
    mov QWORD PTR [rsp+0x50], r11
    movdqu XMMWORD PTR [rsp+0x60], xmm0
    movdqu XMMWORD PTR [rsp+0x70], xmm1
    movdqu XMMWORD PTR [rsp+0x80], xmm2
    movdqu XMMWORD PTR [rsp+0x90], xmm3
    movdqu XMMWORD PTR [rsp+0xa0], xmm4
    movdqu XMMWORD PTR [rsp+0xb0], xmm5
    call edf6mlSessionCanEnterState4
    test eax, eax
    je .Lmissionstart_denied
.Lmissionstart_allowed:
    movdqu xmm5, XMMWORD PTR [rsp+0xb0]
    movdqu xmm4, XMMWORD PTR [rsp+0xa0]
    movdqu xmm3, XMMWORD PTR [rsp+0x90]
    movdqu xmm2, XMMWORD PTR [rsp+0x80]
    movdqu xmm1, XMMWORD PTR [rsp+0x70]
    movdqu xmm0, XMMWORD PTR [rsp+0x60]
    mov r11, QWORD PTR [rsp+0x50]
    mov r10, QWORD PTR [rsp+0x48]
    mov rax, QWORD PTR [rsp+0x40]
    mov r9, QWORD PTR [rsp+0x38]
    mov r8, QWORD PTR [rsp+0x30]
    mov rdx, QWORD PTR [rsp+0x28]
    mov rcx, QWORD PTR [rsp+0x20]
    add rsp, 0xc8
.Lmissionstart_replay:
    # Original fourteen bytes; native code continues at EDF+0x90481E.
    push rbx
    sub rsp, 0x20
    mov eax, DWORD PTR [rdx]
    mov rbx, rcx
    cmp eax, 4
    jmp QWORD PTR [rip+g_edf6ml_session_missionstart_return]
.Lmissionstart_denied:
    # Same volatile restore; the native callback is not executed.
    movdqu xmm5, XMMWORD PTR [rsp+0xb0]
    movdqu xmm4, XMMWORD PTR [rsp+0xa0]
    movdqu xmm3, XMMWORD PTR [rsp+0x90]
    movdqu xmm2, XMMWORD PTR [rsp+0x80]
    movdqu xmm1, XMMWORD PTR [rsp+0x70]
    movdqu xmm0, XMMWORD PTR [rsp+0x60]
    mov r11, QWORD PTR [rsp+0x50]
    mov r10, QWORD PTR [rsp+0x48]
    mov rax, QWORD PTR [rsp+0x40]
    mov r9, QWORD PTR [rsp+0x38]
    mov r8, QWORD PTR [rsp+0x30]
    mov rdx, QWORD PTR [rsp+0x28]
    mov rcx, QWORD PTR [rsp+0x20]
    add rsp, 0xc8
    ret

# HF21 default-OFF V3 owner+Room variant for canonical EDF+0x12BDF22.
# Installed only when SessionV3Experimental=1. Native owner helper replay is
# identical to the V1 hook; RBX is the proven live Room/service object.
.extern edf6mlSessionObserveLobbyOwnerAndRoom
.globl ASMedf6mlSessionOwnerRoomObserveV3
.def ASMedf6mlSessionOwnerRoomObserveV3; .scl 2; .type 32; .endef
ASMedf6mlSessionOwnerRoomObserveV3:
    lea rcx, [rbp+0x2e0]
    call QWORD PTR [rip+g_edf6ml_session_owner_helper]
    mov r13, rax
    mov rcx, rax
    mov rdx, rbx
    call edf6mlSessionObserveLobbyOwnerAndRoom
    mov rax, r13
    jmp QWORD PTR [rip+g_edf6ml_session_owner_return]


# Exact active-MissionPack commit observer at EDF+0x708A06.
# Replays the overwritten 14 bytes semantically and mirrors only the value that
# the native store actually commits. Mirror work preserves FLAGS/RCX.
.globl ASMedf6mlExecScopeCommit708A
.def ASMedf6mlExecScopeCommit708A; .scl 2; .type 32; .endef
ASMedf6mlExecScopeCommit708A:
    mov DWORD PTR [r8+0x14fd0], eax
    pushfq
    push rcx
    mov rcx, QWORD PTR [rip+g_edf6ml_exec_scope_cell_addr]
    test rcx, rcx
    je .Lscope708a_done
    mov DWORD PTR [rcx], eax
.Lscope708a_done:
    pop rcx
    popfq
    mov rax, QWORD PTR [r14+0x40]
    mov rdx, QWORD PTR [rax]
    jmp QWORD PTR [rip+g_edf6ml_exec_scope_commit708a_return]

# Exact active-MissionPack commit observer at EDF+0x70C331.
# The original RIP-relative MissionMgr load is replayed symbolically through the
# already-published canonical MissionMgr global address.
.globl ASMedf6mlExecScopeCommit70C3
.def ASMedf6mlExecScopeCommit70C3; .scl 2; .type 32; .endef
ASMedf6mlExecScopeCommit70C3:
    mov DWORD PTR [rdx+0x14fd0], eax
    pushfq
    push rcx
    mov rcx, QWORD PTR [rip+g_edf6ml_exec_scope_cell_addr]
    test rcx, rcx
    je .Lscope70c3_done
    mov DWORD PTR [rcx], eax
.Lscope70c3_done:
    pop rcx
    popfq
    mov rbx, QWORD PTR [rip+g_edf6ml_session_missionmgr_global_addr]
    mov rbx, QWORD PTR [rbx]
    lea r8, [rbp+0x50]
    jmp QWORD PTR [rip+g_edf6ml_exec_scope_commit70c3_return]
