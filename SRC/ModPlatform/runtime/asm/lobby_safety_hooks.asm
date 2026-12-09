.code
EXTERN hook_lobbyCreateCapture:PROC
EXTERN hook_lobbyPublicGuard:PROC
EXTERN hook_lobbyRoomSettings:PROC
EXTERN hook_lobbyCampaignCommit:PROC
EXTERN hook_lobbyCampaignField904B:PROC
EXTERN hook_lobbyCampaignField925A:PROC
EXTERN hook_lobbyRoomExitReset:PROC
EXTERN hook_lobbyJoinReset:PROC
EXTERN hook_lobbyRoomEnter:PROC
EXTERN hook_lobbyFinalCampaignCommit:PROC
EXTERN hook_lobbyDLCSelectRequest:PROC
EXTERN hook_lobbyScriptSetModeGate:PROC
EXTERN hook_lobbyAsyncCampaignCommit:PROC
EXTERN lobbyMissionMgrGlobalAddr:QWORD
EXTERN lobbyGetOnlineRoomTypeAddr:QWORD
EXTERN lobbyPublicZeroBranchAddr:QWORD
EXTERN lobbyCreateRetAddr:QWORD
EXTERN lobbyPublicRetAddr:QWORD
EXTERN lobbySettingsRetAddr:QWORD
EXTERN lobbyCampaignRetAddr:QWORD
EXTERN lobbyCampaign904BRetAddr:QWORD
EXTERN lobbyCampaign925ARetAddr:QWORD
EXTERN lobbyRoomExitRetAddr:QWORD
EXTERN lobbyJoinRetAddr:QWORD
EXTERN lobbyRoomEnterRetAddr:QWORD
EXTERN lobbyHUiRoomVtableAddr:QWORD
EXTERN lobbyFinalCampaignCommitRetAddr:QWORD
EXTERN lobbyDLCSelectRequestRetAddr:QWORD
EXTERN lobbyScriptSetModeCallAddr:QWORD
EXTERN lobbyScriptSetModeSuccessAddr:QWORD
EXTERN lobbyScriptSetModeFalseAddr:QWORD
EXTERN lobbyAsyncCampaignCommitRetAddr:QWORD

SAVE_BODY_VOLATILES MACRO
    sub rsp, 0C0h
    mov QWORD PTR [rsp+020h], rcx
    mov QWORD PTR [rsp+028h], rdx
    mov QWORD PTR [rsp+030h], r8
    mov QWORD PTR [rsp+038h], r9
    mov QWORD PTR [rsp+040h], rax
    mov QWORD PTR [rsp+048h], r10
    mov QWORD PTR [rsp+050h], r11
    movdqu XMMWORD PTR [rsp+060h], xmm0
    movdqu XMMWORD PTR [rsp+070h], xmm1
    movdqu XMMWORD PTR [rsp+080h], xmm2
    movdqu XMMWORD PTR [rsp+090h], xmm3
    movdqu XMMWORD PTR [rsp+0A0h], xmm4
    movdqu XMMWORD PTR [rsp+0B0h], xmm5
ENDM
RESTORE_BODY_VOLATILES MACRO
    movdqu xmm5, XMMWORD PTR [rsp+0B0h]
    movdqu xmm4, XMMWORD PTR [rsp+0A0h]
    movdqu xmm3, XMMWORD PTR [rsp+090h]
    movdqu xmm2, XMMWORD PTR [rsp+080h]
    movdqu xmm1, XMMWORD PTR [rsp+070h]
    movdqu xmm0, XMMWORD PTR [rsp+060h]
    mov r11, QWORD PTR [rsp+050h]
    mov r10, QWORD PTR [rsp+048h]
    mov rax, QWORD PTR [rsp+040h]
    mov r9, QWORD PTR [rsp+038h]
    mov r8, QWORD PTR [rsp+030h]
    mov rdx, QWORD PTR [rsp+028h]
    mov rcx, QWORD PTR [rsp+020h]
    add rsp, 0C0h
ENDM
SAVE_ENTRY_VOLATILES MACRO
    sub rsp, 0C8h
    mov QWORD PTR [rsp+020h], rcx
    mov QWORD PTR [rsp+028h], rdx
    mov QWORD PTR [rsp+030h], r8
    mov QWORD PTR [rsp+038h], r9
    mov QWORD PTR [rsp+040h], rax
    mov QWORD PTR [rsp+048h], r10
    mov QWORD PTR [rsp+050h], r11
    movdqu XMMWORD PTR [rsp+060h], xmm0
    movdqu XMMWORD PTR [rsp+070h], xmm1
    movdqu XMMWORD PTR [rsp+080h], xmm2
    movdqu XMMWORD PTR [rsp+090h], xmm3
    movdqu XMMWORD PTR [rsp+0A0h], xmm4
    movdqu XMMWORD PTR [rsp+0B0h], xmm5
ENDM
RESTORE_ENTRY_VOLATILES MACRO
    movdqu xmm5, XMMWORD PTR [rsp+0B0h]
    movdqu xmm4, XMMWORD PTR [rsp+0A0h]
    movdqu xmm3, XMMWORD PTR [rsp+090h]
    movdqu xmm2, XMMWORD PTR [rsp+080h]
    movdqu xmm1, XMMWORD PTR [rsp+070h]
    movdqu xmm0, XMMWORD PTR [rsp+060h]
    mov r11, QWORD PTR [rsp+050h]
    mov r10, QWORD PTR [rsp+048h]
    mov rax, QWORD PTR [rsp+040h]
    mov r9, QWORD PTR [rsp+038h]
    mov r8, QWORD PTR [rsp+030h]
    mov rdx, QWORD PTR [rsp+028h]
    mov rcx, QWORD PTR [rsp+020h]
    add rsp, 0C8h
ENDM

PUBLIC ASMLobbyCreateCapture
ASMLobbyCreateCapture PROC
    SAVE_BODY_VOLATILES
    mov ecx, DWORD PTR [rsi+08B0h]
    call hook_lobbyCreateCapture
    RESTORE_BODY_VOLATILES
    mov rcx, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rcx, QWORD PTR [rcx]
    mov eax, DWORD PTR [rsi+08B0h]
    mov DWORD PTR [rcx+014FD0h], eax
    jmp QWORD PTR [lobbyCreateRetAddr]
ASMLobbyCreateCapture ENDP


PUBLIC ASMLobbyDLCSelectRequest
ASMLobbyDLCSelectRequest PROC
    ; EDF+0904DE4h: EDI already contains requested MissionPack. Filter only the
    ; request-local value; do not call MissionMgr::SetMode from the hook.
    SAVE_BODY_VOLATILES
    mov ecx, edi
    call hook_lobbyDLCSelectRequest
    mov edi, eax
    RESTORE_BODY_VOLATILES
    mov rcx, QWORD PTR [rbx+008h]
    add rcx, 0778h
    mov r8d, edi
    jmp QWORD PTR [lobbyDLCSelectRequestRetAddr]
ASMLobbyDLCSelectRequest ENDP

PUBLIC ASMLobbyScriptSetModeGate
ASMLobbyScriptSetModeGate PROC
    ; EDF+070FABEh inside script bool SetMode(int), with native 028h frame live.
    mov rax, QWORD PTR [rcx+020h]
    cmp QWORD PTR [rax+r8*8], 0
    je script_setmode_false

    mov DWORD PTR [rsp+020h], edx
    call hook_lobbyScriptSetModeGate
    mov edx, DWORD PTR [rsp+020h]
    test al, al
    jne script_setmode_false

    mov rax, QWORD PTR [lobbyScriptSetModeCallAddr]
    mov rcx, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rcx, QWORD PTR [rcx]
    call rax
    jmp QWORD PTR [lobbyScriptSetModeSuccessAddr]

script_setmode_false:
    jmp QWORD PTR [lobbyScriptSetModeFalseAddr]
ASMLobbyScriptSetModeGate ENDP

PUBLIC ASMLobbyAsyncCampaignCommit
ASMLobbyAsyncCampaignCommit PROC
    ; EDF+08ED9DDh: EDX is pack, R8 is MissionMgr. Filter only the store.
    SAVE_BODY_VOLATILES
    mov ecx, edx
    call hook_lobbyAsyncCampaignCommit
    mov DWORD PTR [rsp+028h], eax
    RESTORE_BODY_VOLATILES
    mov DWORD PTR [r8+014FD0h], edx
    mov rcx, QWORD PTR [rbx+0A50h]
    jmp QWORD PTR [lobbyAsyncCampaignCommitRetAddr]
ASMLobbyAsyncCampaignCommit ENDP

PUBLIC ASMLobbyFinalCampaignCommit
ASMLobbyFinalCampaignCommit PROC
    sub rsp, 0C0h
    mov QWORD PTR [rsp+030h], r8
    mov QWORD PTR [rsp+038h], r9
    mov QWORD PTR [rsp+048h], r10
    mov QWORD PTR [rsp+050h], r11
    movdqu XMMWORD PTR [rsp+060h], xmm0
    movdqu XMMWORD PTR [rsp+070h], xmm1
    movdqu XMMWORD PTR [rsp+080h], xmm2
    movdqu XMMWORD PTR [rsp+090h], xmm3
    movdqu XMMWORD PTR [rsp+0A0h], xmm4
    movdqu XMMWORD PTR [rsp+0B0h], xmm5

    mov rdx, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rdx, QWORD PTR [rdx]
    mov rcx, QWORD PTR [rdx+0148h]
    movsxd rax, DWORD PTR [rcx+08h]
    mov ecx, DWORD PTR [rcx+rax+074h]
    call hook_lobbyFinalCampaignCommit
    mov DWORD PTR [rsp+058h], eax

    mov rdx, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rdx, QWORD PTR [rdx]
    mov rcx, QWORD PTR [rdx+0148h]
    movsxd rax, DWORD PTR [rcx+08h]
    mov ecx, DWORD PTR [rsp+058h]
    mov DWORD PTR [rdx+014FD0h], ecx

    movdqu xmm5, XMMWORD PTR [rsp+0B0h]
    movdqu xmm4, XMMWORD PTR [rsp+0A0h]
    movdqu xmm3, XMMWORD PTR [rsp+090h]
    movdqu xmm2, XMMWORD PTR [rsp+080h]
    movdqu xmm1, XMMWORD PTR [rsp+070h]
    movdqu xmm0, XMMWORD PTR [rsp+060h]
    mov r11, QWORD PTR [rsp+050h]
    mov r10, QWORD PTR [rsp+048h]
    mov r9, QWORD PTR [rsp+038h]
    mov r8, QWORD PTR [rsp+030h]
    add rsp, 0C0h
    jmp QWORD PTR [lobbyFinalCampaignCommitRetAddr]
ASMLobbyFinalCampaignCommit ENDP

PUBLIC ASMLobbyPublicGuard
ASMLobbyPublicGuard PROC
    SAVE_BODY_VOLATILES
    mov rcx, rbx
    call hook_lobbyPublicGuard
    RESTORE_BODY_VOLATILES
    mov edi, -1
    cmp BYTE PTR [rbx+0994h], 0
    jne public_continue
    jmp QWORD PTR [lobbyPublicZeroBranchAddr]
public_continue:
    jmp QWORD PTR [lobbyPublicRetAddr]
ASMLobbyPublicGuard ENDP

PUBLIC ASMLobbyRoomSettings
ASMLobbyRoomSettings PROC
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomSettings
    RESTORE_BODY_VOLATILES
    mov edx, DWORD PTR [rcx+0940h]
    mov ecx, DWORD PTR [rcx+0930h]
    call QWORD PTR [lobbyGetOnlineRoomTypeAddr]
    jmp QWORD PTR [lobbySettingsRetAddr]
ASMLobbyRoomSettings ENDP

PUBLIC ASMLobbyCampaignCommit
ASMLobbyCampaignCommit PROC
    SAVE_BODY_VOLATILES
    mov rcx, QWORD PTR [rbx+008h]
    call hook_lobbyCampaignCommit
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [rbx+008h]
    mov ecx, DWORD PTR [rax+08B0h]
    mov rax, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    mov DWORD PTR [rax+014FD0h], ecx
    jmp QWORD PTR [lobbyCampaignRetAddr]
ASMLobbyCampaignCommit ENDP

PUBLIC ASMLobbyCampaignField904B
ASMLobbyCampaignField904B PROC
    SAVE_BODY_VOLATILES
    mov rcx, rdi
    call hook_lobbyCampaignField904B
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    mov ecx, DWORD PTR [rdi+020h]
    movaps XMMWORD PTR [rsp+050h], xmm6
    movaps XMMWORD PTR [rsp+040h], xmm7
    mov DWORD PTR [rax+014FD0h], ecx
    jmp QWORD PTR [lobbyCampaign904BRetAddr]
ASMLobbyCampaignField904B ENDP

PUBLIC ASMLobbyCampaignField925A
ASMLobbyCampaignField925A PROC
    SAVE_BODY_VOLATILES
    mov rcx, rbx
    call hook_lobbyCampaignField925A
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [lobbyMissionMgrGlobalAddr]
    mov rax, QWORD PTR [rax]
    mov edx, DWORD PTR [rbx+020h]
    movaps XMMWORD PTR [rsp+050h], xmm6
    movaps XMMWORD PTR [rsp+040h], xmm7
    mov DWORD PTR [rax+014FD0h], edx
    jmp QWORD PTR [lobbyCampaign925ARetAddr]
ASMLobbyCampaignField925A ENDP

PUBLIC ASMLobbyRoomEnter
ASMLobbyRoomEnter PROC
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomEnter
    RESTORE_BODY_VOLATILES
    nop
    mov rax, QWORD PTR [lobbyHUiRoomVtableAddr]
    mov QWORD PTR [rdi], rax
    lea rcx, [rdi+0778h]
    jmp QWORD PTR [lobbyRoomEnterRetAddr]
ASMLobbyRoomEnter ENDP

PUBLIC ASMLobbyRoomExitReset
ASMLobbyRoomExitReset PROC
    SAVE_BODY_VOLATILES
    call hook_lobbyRoomExitReset
    RESTORE_BODY_VOLATILES
    mov rax, QWORD PTR [rcx+008h]
    mov ecx, 1
    mov BYTE PTR [rax+0770h], 1
    jmp QWORD PTR [lobbyRoomExitRetAddr]
ASMLobbyRoomExitReset ENDP

PUBLIC ASMLobbyJoinReset
ASMLobbyJoinReset PROC
    SAVE_ENTRY_VOLATILES
    call hook_lobbyJoinReset
    RESTORE_ENTRY_VOLATILES
    mov QWORD PTR [rsp+010h], rbx
    mov QWORD PTR [rsp+018h], rsi
    mov QWORD PTR [rsp+020h], rdi
    jmp QWORD PTR [lobbyJoinRetAddr]
ASMLobbyJoinReset ENDP
END
