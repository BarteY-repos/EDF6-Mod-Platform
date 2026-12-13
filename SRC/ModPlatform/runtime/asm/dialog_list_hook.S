.intel_syntax noprefix
.text
.extern edf6mlLimitDialogList
.extern g_edf6ml_dialog_list_no_buttons
.extern g_edf6ml_dialog_list_has_buttons

# Entered by a jump from EDF+0x810313, inside HUiDialogBox::Init (80FC50):
# [rbp-0x20] is its pointer to the button group, r14 its InitParam (a sliced
# copy, see CallerParam), rbp the frame that leads to the original. Volatile
# registers are free here (the native code just returned from a call) and the
# frame already has the 32-byte call area.
.globl ASMedf6mlDialogListLimit
.def ASMedf6mlDialogListLimit; .scl 2; .type 32; .endef
ASMedf6mlDialogListLimit:
    mov rcx, [rbp-0x20]
    mov rdx, r14
    mov r8, rbp
    call edf6mlLimitDialogList
    cmp QWORD PTR [r14+0x168], 0
    jne .Lhas_buttons
    # native 81031D..810321, overwritten by the jump
    mov r8b, 1
    xor edx, edx
    jmp QWORD PTR [rip+g_edf6ml_dialog_list_no_buttons]
.Lhas_buttons:
    jmp QWORD PTR [rip+g_edf6ml_dialog_list_has_buttons]

.extern edf6mlDialogRowVisible
.extern edf6mlDialogMouseFocus
.extern edf6mlDialogListUpdate
.extern g_edf6ml_dialog_row_native
.extern g_edf6ml_dialog_row_noscroll
.extern g_edf6ml_dialog_row_visible
.extern g_edf6ml_dialog_row_hidden
.extern g_edf6ml_dialog_focus_a_return
.extern g_edf6ml_dialog_focus_b_return
.extern g_edf6ml_dialog_update_return

# EDF+0x9683E2, inside the cursor's hit test (968220): [rbp] is the parent of the
# tested element, [rbp-0x40] the element. Volatile registers are free here.
.globl ASMedf6mlDialogRowVisible
.def ASMedf6mlDialogRowVisible; .scl 2; .type 32; .endef
ASMedf6mlDialogRowVisible:
    mov rcx, [rbp]
    cmp QWORD PTR [rcx+0xC0], 0
    jne .Lscrolls
    mov rax, rcx
    jmp QWORD PTR [rip+g_edf6ml_dialog_row_noscroll]
.Lscrolls:
    mov rdx, [rbp-0x40]
    call edf6mlDialogRowVisible
    cmp eax, 1
    mov rax, [rbp]
    je .Lvisible
    ja .Lhidden
    jmp QWORD PTR [rip+g_edf6ml_dialog_row_native]
.Lvisible:
    # native 9683F4..9683FF: the scroll offset the resume point adds
    movups xmm0, [rax+0x210]
    movaps [rsp+0x70], xmm0
    jmp QWORD PTR [rip+g_edf6ml_dialog_row_visible]
.Lhidden:
    jmp QWORD PTR [rip+g_edf6ml_dialog_row_hidden]

# EDF+0x7F06E2 and +0x7F07E3, inside the list's mouse selection (7F0480): the row
# under the cursor gets the focus; dil is the function's result.
.globl ASMedf6mlDialogMouseFocusA
.def ASMedf6mlDialogMouseFocusA; .scl 2; .type 32; .endef
ASMedf6mlDialogMouseFocusA:
    mov rcx, rbx
    call edf6mlDialogMouseFocus
    mov dil, 1
    jmp QWORD PTR [rip+g_edf6ml_dialog_focus_a_return]
.globl ASMedf6mlDialogMouseFocusB
.def ASMedf6mlDialogMouseFocusB; .scl 2; .type 32; .endef
ASMedf6mlDialogMouseFocusB:
    mov rcx, [rbp-0x30]
    call edf6mlDialogMouseFocus
    mov dil, 1
    jmp QWORD PTR [rip+g_edf6ml_dialog_focus_b_return]

# EDF+0x83FACF, the update of a vertical list (83FA70): [rdi] is the list, rbx the
# input, rsi the native argument the overwritten instructions read.
.globl ASMedf6mlDialogListUpdate
.def ASMedf6mlDialogListUpdate; .scl 2; .type 32; .endef
ASMedf6mlDialogListUpdate:
    mov rcx, [rdi]
    mov rdx, rbx
    call edf6mlDialogListUpdate
    # native 83FACF..83FADC
    mov rax, [rsi]
    mov ecx, [rax+0x10]
    inc ecx
    test ecx, 0xfffffffe
    jmp QWORD PTR [rip+g_edf6ml_dialog_update_return]
