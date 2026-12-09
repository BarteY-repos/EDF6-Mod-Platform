.intel_syntax noprefix
.text
.extern edf6mlConfiglessAfterBaseConfig
.extern g_edf6ml_config_loadconfig
.extern g_edf6ml_config_init_return
.extern g_edf6ml_config_reload_return

.globl ASMedf6mlConfiglessInitLoad
.def ASMedf6mlConfiglessInitLoad; .scl 2; .type 32; .endef
ASMedf6mlConfiglessInitLoad:
    lea rdx, [rsp+0x58]
    mov rcx, r14
    call QWORD PTR [rip+g_edf6ml_config_loadconfig]
    movzx edx, al
    mov rcx, r14
    call edf6mlConfiglessAfterBaseConfig
    jmp QWORD PTR [rip+g_edf6ml_config_init_return]

.globl ASMedf6mlConfiglessReloadLoad
.def ASMedf6mlConfiglessReloadLoad; .scl 2; .type 32; .endef
ASMedf6mlConfiglessReloadLoad:
    lea rdx, [rsp+0x20]
    mov rcx, rdi
    call QWORD PTR [rip+g_edf6ml_config_loadconfig]
    movzx edx, al
    mov rcx, rdi
    call edf6mlConfiglessAfterBaseConfig
    test al, al
    jmp QWORD PTR [rip+g_edf6ml_config_reload_return]
