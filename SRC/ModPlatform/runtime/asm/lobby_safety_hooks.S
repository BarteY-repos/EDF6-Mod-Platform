.intel_syntax noprefix
.text

.extern hook_lobbyCreateCapture
.extern hook_lobbyPublicGuard
.extern hook_lobbyRoomSettings
.extern hook_lobbyCampaignCommit
.extern hook_lobbyCampaignField904B
.extern hook_lobbyCampaignField925A
.extern hook_lobbyRoomExitReset
.extern hook_lobbyJoinReset
.extern hook_lobbyRoomEnter
.extern hook_lobbyFinalCampaignCommit
.extern hook_lobbyDLCSelectRequest
.extern hook_lobbyScriptSetModeGate
.extern hook_lobbyAsyncCampaignCommit
.extern hook_lobbyTranslatePublishedPack
.extern lobbyMissionMgrGlobalAddr
.extern lobbyGetOnlineRoomTypeAddr
.extern lobbyPublicZeroBranchAddr
.extern lobbyCreateRetAddr
.extern lobbyPublicRetAddr
.extern lobbySettingsRetAddr
.extern lobbyCampaignRetAddr
.extern lobbyCampaign904BRetAddr
.extern lobbyCampaign925ARetAddr
.extern lobbyRoomExitRetAddr
.extern lobbyJoinRetAddr
.extern lobbyRoomEnterRetAddr
.extern lobbyHUiRoomVtableAddr
.extern lobbyFinalCampaignCommitRetAddr
.extern lobbyDLCSelectRequestRetAddr
.extern lobbyScriptSetModeCallAddr
.extern lobbyScriptSetModeSuccessAddr
.extern lobbyScriptSetModeFalseAddr
.extern lobbyAsyncCampaignCommitRetAddr

# Body-hook frame: all six original V0G seams and RoomExit are reached after
# a native prolog with RSP%16==0. 0xC0 keeps it aligned before CALL.
.macro SAVE_BODY_VOLATILES
    sub rsp, 0xc0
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
.endm
.macro RESTORE_BODY_VOLATILES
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
    add rsp, 0xc0
.endm

# Entry-hook frame: RoomCreate_Join is hooked before its native prolog, where
# Win64 function-entry RSP%16==8. 0xC8 (8 mod 16) gives aligned helper CALL.
.macro SAVE_ENTRY_VOLATILES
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
.endm
.macro RESTORE_ENTRY_VOLATILES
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
.endm

.globl ASMLobbyCreateCapture
.def ASMLobbyCreateCapture; .scl 2; .type 32; .endef
ASMLobbyCreateCapture:
    SAVE_BODY_VOLATILES
    mov ecx, DWORD PTR [rsi+0x8b0]
    call hook_lobbyCreateCapture
    RESTORE_BODY_VOLATILES
    # Native semantic replay. Do NOT copy the original RIP-relative mov raw.
    mov rcx, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rcx, QWORD PTR [rcx]
    mov eax, DWORD PTR [rsi+0x8b0]
    mov DWORD PTR [rcx+0x14fd0], eax
    jmp QWORD PTR [rip+lobbyCreateRetAddr]


.globl ASMLobbyDLCSelectRequest
.def ASMLobbyDLCSelectRequest; .scl 2; .type 32; .endef
ASMLobbyDLCSelectRequest:
    # EDF+0x904DE4: native callback has already loaded the requested pack into
    # EDI, but has not yet run its resolver or request builder. Filter only EDI.
    # There is deliberately no call into MissionMgr::SetMode here.
    SAVE_BODY_VOLATILES
    mov ecx, edi
    call hook_lobbyDLCSelectRequest
    mov edi, eax
    RESTORE_BODY_VOLATILES
    # Exact semantic replay of EDF+0x904DE4..0x904DF1 using RBX, which the
    # native callback established as HUiRoom this before this seam.
    mov rcx, QWORD PTR [rbx+0x8]
    add rcx, 0x778
    mov r8d, edi
    jmp QWORD PTR [rip+lobbyDLCSelectRequestRetAddr]

.globl ASMLobbyScriptSetModeGate
.def ASMLobbyScriptSetModeGate; .scl 2; .type 32; .endef
ASMLobbyScriptSetModeGate:
    # EDF+0x70FABE is inside the script-facing bool SetMode(int) wrapper after
    # its native stack frame/global MissionMgr load.  Replay the native slot
    # validity check first; only a valid requested outer mode reaches policy.
    mov rax, QWORD PTR [rcx+0x20]
    cmp QWORD PTR [rax+r8*8], 0
    je .L_script_setmode_false

    # Existing wrapper frame already supplies Win64 shadow space/alignment.
    # Preserve requested index across the pure helper call in the one spare
    # qword of the wrapper's 0x28-byte frame.
    mov DWORD PTR [rsp+0x20], edx
    call hook_lobbyScriptSetModeGate
    mov edx, DWORD PTR [rsp+0x20]
    test al, al
    jne .L_script_setmode_false

    # Allowed path: execute exactly the one native SetMode call vanilla would
    # have made, then return through the original success epilog.
    mov rax, QWORD PTR [rip+lobbyScriptSetModeCallAddr]
    mov rcx, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rcx, QWORD PTR [rcx]
    call rax
    jmp QWORD PTR [rip+lobbyScriptSetModeSuccessAddr]

.L_script_setmode_false:
    # Veto/invalid-slot path uses vanilla's own false-return epilog.  In the
    # veto case MissionMgr::SetMode has not been called at all.
    jmp QWORD PTR [rip+lobbyScriptSetModeFalseAddr]

.globl ASMLobbyAsyncCampaignCommit
.def ASMLobbyAsyncCampaignCommit; .scl 2; .type 32; .endef
ASMLobbyAsyncCampaignCommit:
    # EDF+0x8ED9DD: EDX is the pack re-read from current MissionMgr+0x148 and
    # R8 is MissionMgr. Filter only the published active-pack value.
    SAVE_BODY_VOLATILES
    mov ecx, edx
    call hook_lobbyAsyncCampaignCommit
    # RESTORE_BODY_VOLATILES reloads RDX from this slot; replace its saved low
    # dword with the filtered pack. Native MOV EDX zero-extended RDX here.
    mov DWORD PTR [rsp+0x28], eax
    RESTORE_BODY_VOLATILES
    test edx, edx
    js .Lasynccampaign_skip_publish
    mov DWORD PTR [r8+0x14fd0], edx
.Lasynccampaign_skip_publish:
    mov rcx, QWORD PTR [rbx+0xa50]
    jmp QWORD PTR [rip+lobbyAsyncCampaignCommitRetAddr]

.globl ASMLobbyFinalCampaignCommit
.def ASMLobbyFinalCampaignCommit; .scl 2; .type 32; .endef
ASMLobbyFinalCampaignCommit:
    # EDF+0x9008F4..0x90090F is the unconditional existing-room active-pack
    # commit. D92B0 only controls warning/entitlement UI and both its true and
    # false paths converge here, so policy must filter the value at this seam.
    sub rsp, 0xc0
    mov QWORD PTR [rsp+0x30], r8
    mov QWORD PTR [rsp+0x38], r9
    mov QWORD PTR [rsp+0x48], r10
    mov QWORD PTR [rsp+0x50], r11
    movdqu XMMWORD PTR [rsp+0x60], xmm0
    movdqu XMMWORD PTR [rsp+0x70], xmm1
    movdqu XMMWORD PTR [rsp+0x80], xmm2
    movdqu XMMWORD PTR [rsp+0x90], xmm3
    movdqu XMMWORD PTR [rsp+0xa0], xmm4
    movdqu XMMWORD PTR [rsp+0xb0], xmm5

    mov rdx, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rdx, QWORD PTR [rdx]
    mov rcx, QWORD PTR [rdx+0x148]
    movsxd rax, DWORD PTR [rcx+0x8]
    mov ecx, DWORD PTR [rcx+rax+0x74]
    call hook_lobbyFinalCampaignCommit
    mov DWORD PTR [rsp+0x58], eax

    # Reconstruct the native post-state (RDX=MissionMgr, RAX=ModeList index),
    # but commit/leave RCX as the policy-filtered pack so downstream code sees
    # the same identity that was actually published.
    mov rdx, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rdx, QWORD PTR [rdx]
    mov rcx, QWORD PTR [rdx+0x148]
    movsxd rax, DWORD PTR [rcx+0x8]
    mov ecx, DWORD PTR [rsp+0x58]
    test ecx, ecx
    js .Lfinalcampaign_skip_publish
    mov DWORD PTR [rdx+0x14fd0], ecx
    jmp .Lfinalcampaign_after_publish
.Lfinalcampaign_skip_publish:
    mov ecx, DWORD PTR [rdx+0x14fd0]
.Lfinalcampaign_after_publish:
    movdqu xmm5, XMMWORD PTR [rsp+0xb0]
    movdqu xmm4, XMMWORD PTR [rsp+0xa0]
    movdqu xmm3, XMMWORD PTR [rsp+0x90]
    movdqu xmm2, XMMWORD PTR [rsp+0x80]
    movdqu xmm1, XMMWORD PTR [rsp+0x70]
    movdqu xmm0, XMMWORD PTR [rsp+0x60]
    mov r11, QWORD PTR [rsp+0x50]
    mov r10, QWORD PTR [rsp+0x48]
    mov r9, QWORD PTR [rsp+0x38]
    mov r8, QWORD PTR [rsp+0x30]
    add rsp, 0xc0
    jmp QWORD PTR [rip+lobbyFinalCampaignCommitRetAddr]

.globl ASMLobbyPublicGuard
.def ASMLobbyPublicGuard; .scl 2; .type 32; .endef
ASMLobbyPublicGuard:
    SAVE_BODY_VOLATILES
    mov rcx, rbx
    call hook_lobbyPublicGuard
    RESTORE_BODY_VOLATILES
    mov edi, -1
    cmp BYTE PTR [rbx+0x994], 0
    jne 1f
    jmp QWORD PTR [rip+lobbyPublicZeroBranchAddr]
1:
    jmp QWORD PTR [rip+lobbyPublicRetAddr]

.globl ASMLobbyRoomSettings
.def ASMLobbyRoomSettings; .scl 2; .type 32; .endef
ASMLobbyRoomSettings:
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomSettings
    RESTORE_BODY_VOLATILES
    mov edx, DWORD PTR [rcx+0x940]
    mov ecx, DWORD PTR [rcx+0x930]
    call QWORD PTR [rip+lobbyGetOnlineRoomTypeAddr]
    jmp QWORD PTR [rip+lobbySettingsRetAddr]

.globl ASMLobbyCampaignCommit
.def ASMLobbyCampaignCommit; .scl 2; .type 32; .endef
ASMLobbyCampaignCommit:
    SAVE_BODY_VOLATILES
    mov rcx, QWORD PTR [rbx+0x8]
    call hook_lobbyCampaignCommit
    mov rax, QWORD PTR [rbx+0x8]
    mov ecx, DWORD PTR [rax+0x8b0]
    call hook_lobbyTranslatePublishedPack
    mov DWORD PTR [rsp+0x20], eax
    mov DWORD PTR [rsp+0x24], 0
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    test ecx, ecx
    js .Lfirstcampaign_skip_publish
    mov DWORD PTR [rax+0x14fd0], ecx
.Lfirstcampaign_skip_publish:
    jmp QWORD PTR [rip+lobbyCampaignRetAddr]

.globl ASMLobbyCampaignField904B
.def ASMLobbyCampaignField904B; .scl 2; .type 32; .endef
ASMLobbyCampaignField904B:
    SAVE_BODY_VOLATILES
    mov rcx, rdi
    call hook_lobbyCampaignField904B
    mov ecx, DWORD PTR [rdi+0x20]
    call hook_lobbyTranslatePublishedPack
    mov DWORD PTR [rsp+0x20], eax
    mov DWORD PTR [rsp+0x24], 0
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    movaps XMMWORD PTR [rsp+0x50], xmm6
    movaps XMMWORD PTR [rsp+0x40], xmm7
    test ecx, ecx
    js .Lsecondcampaign_skip_publish
    mov DWORD PTR [rax+0x14fd0], ecx
.Lsecondcampaign_skip_publish:
    jmp QWORD PTR [rip+lobbyCampaign904BRetAddr]

.globl ASMLobbyCampaignField925A
.def ASMLobbyCampaignField925A; .scl 2; .type 32; .endef
ASMLobbyCampaignField925A:
    SAVE_BODY_VOLATILES
    mov rcx, rbx
    call hook_lobbyCampaignField925A
    mov ecx, DWORD PTR [rbx+0x20]
    call hook_lobbyTranslatePublishedPack
    mov DWORD PTR [rsp+0x28], eax
    mov DWORD PTR [rsp+0x2c], 0
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [rip+lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    movaps XMMWORD PTR [rsp+0x50], xmm6
    movaps XMMWORD PTR [rsp+0x40], xmm7
    test edx, edx
    js .Lthirdcampaign_skip_publish
    mov DWORD PTR [rax+0x14fd0], edx
.Lthirdcampaign_skip_publish:
    jmp QWORD PTR [rip+lobbyCampaign925ARetAddr]

.globl ASMLobbyRoomEnter
.def ASMLobbyRoomEnter; .scl 2; .type 32; .endef
ASMLobbyRoomEnter:
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomEnter
    RESTORE_BODY_VOLATILES
    # Reconstruct the overwritten HUiRoom constructor sequence symbolically.
    # Original: nop; lea rax,[rip+HUiRoom_vftable]; mov [rdi],rax; lea rcx,[rdi+0x778].
    nop
    mov rax, QWORD PTR [rip+lobbyHUiRoomVtableAddr]
    mov QWORD PTR [rdi], rax
    lea rcx, [rdi+0x778]
    jmp QWORD PTR [rip+lobbyRoomEnterRetAddr]

.globl ASMLobbyRoomExitReset
.def ASMLobbyRoomExitReset; .scl 2; .type 32; .endef
ASMLobbyRoomExitReset:
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomExitReset
    RESTORE_BODY_VOLATILES
    # Position-independent original instructions; exact replay is safe here.
    mov rax, QWORD PTR [rcx+0x8]
    mov ecx, 1
    mov BYTE PTR [rax+0x770], 1
    jmp QWORD PTR [rip+lobbyRoomExitRetAddr]

.globl ASMLobbyJoinReset
.def ASMLobbyJoinReset; .scl 2; .type 32; .endef
ASMLobbyJoinReset:
    SAVE_ENTRY_VOLATILES
    call hook_lobbyJoinReset
    RESTORE_ENTRY_VOLATILES
    # Exact native 15-byte entry prolog; no relative operands.
    mov QWORD PTR [rsp+0x10], rbx
    mov QWORD PTR [rsp+0x18], rsi
    mov QWORD PTR [rsp+0x20], rdi
    jmp QWORD PTR [rip+lobbyJoinRetAddr]
