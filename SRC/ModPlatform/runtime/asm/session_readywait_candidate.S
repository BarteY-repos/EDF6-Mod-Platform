.intel_syntax noprefix
.text
# HF22 default-OFF V3 gate for canonical Request_ReadyWait callback
# EDF+0x8FD8F0. win32_runtime.cpp installs it only when SessionV3Experimental=1.
# Native first 15 bytes are replayed only on allow; deny returns before any
# native callback mutation. The C++ bridge decision function is expected to be
# fail-closed and one-shot for custom content; custom->vanilla requires the
# authenticated VanillaReset/VanillaAck barrier before allow.
.extern edf6mlSessionReadyWaitShouldEnter
.extern g_edf6ml_session_readywait_return

.globl ASMedf6mlSessionReadyWaitGateCandidate
.def ASMedf6mlSessionReadyWaitGateCandidate; .scl 2; .type 32; .endef
ASMedf6mlSessionReadyWaitGateCandidate:
    # Win64 function entry: rsp % 16 == 8. Reserve 0xc8 -> aligned call,
    # including 32-byte shadow. Preserve every volatile register because this
    # is an entry detour and the native callback contract is not ours to narrow.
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
    # RCX remains the original HUiRoom/receiver pointer.
    call edf6mlSessionReadyWaitShouldEnter
    test eax, eax
    je .Lreadywait_denied

.Lreadywait_allowed:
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
    # Exact canonical stolen bytes at EDF+0x8FD8F0..0x8FD8FE.
    mov QWORD PTR [rsp+0x10], rbx
    mov QWORD PTR [rsp+0x18], rsi
    mov QWORD PTR [rsp+0x20], rdi
    jmp QWORD PTR [rip+g_edf6ml_session_readywait_return]

.Lreadywait_denied:
    # Preserve caller-visible volatile state as an extra conservative measure,
    # then return before the native callback body executes.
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
