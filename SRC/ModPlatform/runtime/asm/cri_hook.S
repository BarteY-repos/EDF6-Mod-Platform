.intel_syntax noprefix
.text
.extern edf6mlCriPrepare
.extern edf6mlOnBootPrepare
.extern g_edf6ml_cri_return
.extern g_edf6ml_onboot_return
.extern g_edf6ml_onboot_native_slot

.globl ASMedf6mlCriEntry
.def ASMedf6mlCriEntry; .scl 2; .type 32; .endef
ASMedf6mlCriEntry:
    sub rsp, 0x68
    mov QWORD PTR [rsp+0x20], rcx
    mov QWORD PTR [rsp+0x28], rdx
    mov QWORD PTR [rsp+0x30], r8
    mov QWORD PTR [rsp+0x38], r9
    mov QWORD PTR [rsp+0x40], rax
    mov QWORD PTR [rsp+0x48], r10
    mov QWORD PTR [rsp+0x50], r11
    call edf6mlCriPrepare
    mov r11, QWORD PTR [rsp+0x50]
    mov r10, QWORD PTR [rsp+0x48]
    mov rax, QWORD PTR [rsp+0x40]
    mov r9, QWORD PTR [rsp+0x38]
    mov r8, QWORD PTR [rsp+0x30]
    mov rdx, QWORD PTR [rsp+0x28]
    mov rcx, QWORD PTR [rsp+0x20]
    add rsp, 0x68
    .byte 0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x55,0x57,0x41,0x56,0x48,0x8b,0xec
    jmp QWORD PTR [rip+g_edf6ml_cri_return]

.globl ASMedf6mlOnBootEntry
.def ASMedf6mlOnBootEntry; .scl 2; .type 32; .endef
ASMedf6mlOnBootEntry:
    sub rsp, 0x68
    mov QWORD PTR [rsp+0x20], rcx
    mov QWORD PTR [rsp+0x28], rdx
    mov QWORD PTR [rsp+0x30], r8
    mov QWORD PTR [rsp+0x38], r9
    mov QWORD PTR [rsp+0x40], rax
    mov QWORD PTR [rsp+0x48], r10
    mov QWORD PTR [rsp+0x50], r11
    call edf6mlOnBootPrepare
    mov r11, QWORD PTR [rsp+0x50]
    mov r10, QWORD PTR [rsp+0x48]
    mov rax, QWORD PTR [rsp+0x40]
    mov r9, QWORD PTR [rsp+0x38]
    mov r8, QWORD PTR [rsp+0x30]
    mov rdx, QWORD PTR [rsp+0x28]
    mov rcx, QWORD PTR [rsp+0x20]
    add rsp, 0x68
    # Relocated semantics of the canonical 16-byte CPP_OnBoot prefix.
    # Original @ EDF+0x707136 is RIP-relative:
    #   mov rcx, [rip+0x19AC5CB]  -> native slot EDF+0x20B3708
    # Raw byte replay here would point at the wrong address because this stub
    # lives in winmm.dll.  Load the absolute native slot address through our
    # module-local pointer, then dereference it without clobbering any register
    # other than RCX (matching the original prologue's externally visible state).
    .byte 0x40,0x53                         # push rbx
    .byte 0x48,0x83,0xec,0x20               # sub rsp, 0x20
    mov rcx, QWORD PTR [rip+g_edf6ml_onboot_native_slot]
    mov rcx, QWORD PTR [rcx]
    test rcx, rcx
    jmp QWORD PTR [rip+g_edf6ml_onboot_return]
