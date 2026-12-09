.text
.p2align 4
.extern g_edf6ml_winmm_proxy_state
.extern edf6mlWinmmProxyWaitTarget
.globl edf6ml_winmm_proxy_slow_dispatch
edf6ml_winmm_proxy_slow_dispatch:
  subq $136, %rsp
  movq %rcx, 32(%rsp)
  movq %rdx, 40(%rsp)
  movq %r8, 48(%rsp)
  movq %r9, 56(%rsp)
  movdqu %xmm0, 64(%rsp)
  movdqu %xmm1, 80(%rsp)
  movdqu %xmm2, 96(%rsp)
  movdqu %xmm3, 112(%rsp)
  movl %r10d, %ecx
  call edf6mlWinmmProxyWaitTarget
  movq %rax, %r11
  movq 32(%rsp), %rcx
  movq 40(%rsp), %rdx
  movq 48(%rsp), %r8
  movq 56(%rsp), %r9
  movdqu 64(%rsp), %xmm0
  movdqu 80(%rsp), %xmm1
  movdqu 96(%rsp), %xmm2
  movdqu 112(%rsp), %xmm3
  addq $136, %rsp
  jmp *%r11

.globl edf6ml_winmm_stub_1
.extern g_edf6ml_winmm_target_1
edf6ml_winmm_stub_1:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_1
  jmp *g_edf6ml_winmm_target_1(%rip)
.L_edf6ml_winmm_slow_1:
  movl $1, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_2
.extern g_edf6ml_winmm_target_2
edf6ml_winmm_stub_2:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_2
  jmp *g_edf6ml_winmm_target_2(%rip)
.L_edf6ml_winmm_slow_2:
  movl $2, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_3
.extern g_edf6ml_winmm_target_3
edf6ml_winmm_stub_3:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_3
  jmp *g_edf6ml_winmm_target_3(%rip)
.L_edf6ml_winmm_slow_3:
  movl $3, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_4
.extern g_edf6ml_winmm_target_4
edf6ml_winmm_stub_4:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_4
  jmp *g_edf6ml_winmm_target_4(%rip)
.L_edf6ml_winmm_slow_4:
  movl $4, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_5
.extern g_edf6ml_winmm_target_5
edf6ml_winmm_stub_5:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_5
  jmp *g_edf6ml_winmm_target_5(%rip)
.L_edf6ml_winmm_slow_5:
  movl $5, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_6
.extern g_edf6ml_winmm_target_6
edf6ml_winmm_stub_6:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_6
  jmp *g_edf6ml_winmm_target_6(%rip)
.L_edf6ml_winmm_slow_6:
  movl $6, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_7
.extern g_edf6ml_winmm_target_7
edf6ml_winmm_stub_7:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_7
  jmp *g_edf6ml_winmm_target_7(%rip)
.L_edf6ml_winmm_slow_7:
  movl $7, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_8
.extern g_edf6ml_winmm_target_8
edf6ml_winmm_stub_8:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_8
  jmp *g_edf6ml_winmm_target_8(%rip)
.L_edf6ml_winmm_slow_8:
  movl $8, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_9
.extern g_edf6ml_winmm_target_9
edf6ml_winmm_stub_9:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_9
  jmp *g_edf6ml_winmm_target_9(%rip)
.L_edf6ml_winmm_slow_9:
  movl $9, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_10
.extern g_edf6ml_winmm_target_10
edf6ml_winmm_stub_10:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_10
  jmp *g_edf6ml_winmm_target_10(%rip)
.L_edf6ml_winmm_slow_10:
  movl $10, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_11
.extern g_edf6ml_winmm_target_11
edf6ml_winmm_stub_11:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_11
  jmp *g_edf6ml_winmm_target_11(%rip)
.L_edf6ml_winmm_slow_11:
  movl $11, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_12
.extern g_edf6ml_winmm_target_12
edf6ml_winmm_stub_12:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_12
  jmp *g_edf6ml_winmm_target_12(%rip)
.L_edf6ml_winmm_slow_12:
  movl $12, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_13
.extern g_edf6ml_winmm_target_13
edf6ml_winmm_stub_13:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_13
  jmp *g_edf6ml_winmm_target_13(%rip)
.L_edf6ml_winmm_slow_13:
  movl $13, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_14
.extern g_edf6ml_winmm_target_14
edf6ml_winmm_stub_14:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_14
  jmp *g_edf6ml_winmm_target_14(%rip)
.L_edf6ml_winmm_slow_14:
  movl $14, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_15
.extern g_edf6ml_winmm_target_15
edf6ml_winmm_stub_15:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_15
  jmp *g_edf6ml_winmm_target_15(%rip)
.L_edf6ml_winmm_slow_15:
  movl $15, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_16
.extern g_edf6ml_winmm_target_16
edf6ml_winmm_stub_16:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_16
  jmp *g_edf6ml_winmm_target_16(%rip)
.L_edf6ml_winmm_slow_16:
  movl $16, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_17
.extern g_edf6ml_winmm_target_17
edf6ml_winmm_stub_17:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_17
  jmp *g_edf6ml_winmm_target_17(%rip)
.L_edf6ml_winmm_slow_17:
  movl $17, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_18
.extern g_edf6ml_winmm_target_18
edf6ml_winmm_stub_18:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_18
  jmp *g_edf6ml_winmm_target_18(%rip)
.L_edf6ml_winmm_slow_18:
  movl $18, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_19
.extern g_edf6ml_winmm_target_19
edf6ml_winmm_stub_19:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_19
  jmp *g_edf6ml_winmm_target_19(%rip)
.L_edf6ml_winmm_slow_19:
  movl $19, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_20
.extern g_edf6ml_winmm_target_20
edf6ml_winmm_stub_20:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_20
  jmp *g_edf6ml_winmm_target_20(%rip)
.L_edf6ml_winmm_slow_20:
  movl $20, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_21
.extern g_edf6ml_winmm_target_21
edf6ml_winmm_stub_21:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_21
  jmp *g_edf6ml_winmm_target_21(%rip)
.L_edf6ml_winmm_slow_21:
  movl $21, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_22
.extern g_edf6ml_winmm_target_22
edf6ml_winmm_stub_22:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_22
  jmp *g_edf6ml_winmm_target_22(%rip)
.L_edf6ml_winmm_slow_22:
  movl $22, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_23
.extern g_edf6ml_winmm_target_23
edf6ml_winmm_stub_23:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_23
  jmp *g_edf6ml_winmm_target_23(%rip)
.L_edf6ml_winmm_slow_23:
  movl $23, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_24
.extern g_edf6ml_winmm_target_24
edf6ml_winmm_stub_24:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_24
  jmp *g_edf6ml_winmm_target_24(%rip)
.L_edf6ml_winmm_slow_24:
  movl $24, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_25
.extern g_edf6ml_winmm_target_25
edf6ml_winmm_stub_25:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_25
  jmp *g_edf6ml_winmm_target_25(%rip)
.L_edf6ml_winmm_slow_25:
  movl $25, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_26
.extern g_edf6ml_winmm_target_26
edf6ml_winmm_stub_26:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_26
  jmp *g_edf6ml_winmm_target_26(%rip)
.L_edf6ml_winmm_slow_26:
  movl $26, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_27
.extern g_edf6ml_winmm_target_27
edf6ml_winmm_stub_27:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_27
  jmp *g_edf6ml_winmm_target_27(%rip)
.L_edf6ml_winmm_slow_27:
  movl $27, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_28
.extern g_edf6ml_winmm_target_28
edf6ml_winmm_stub_28:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_28
  jmp *g_edf6ml_winmm_target_28(%rip)
.L_edf6ml_winmm_slow_28:
  movl $28, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_29
.extern g_edf6ml_winmm_target_29
edf6ml_winmm_stub_29:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_29
  jmp *g_edf6ml_winmm_target_29(%rip)
.L_edf6ml_winmm_slow_29:
  movl $29, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_30
.extern g_edf6ml_winmm_target_30
edf6ml_winmm_stub_30:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_30
  jmp *g_edf6ml_winmm_target_30(%rip)
.L_edf6ml_winmm_slow_30:
  movl $30, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_31
.extern g_edf6ml_winmm_target_31
edf6ml_winmm_stub_31:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_31
  jmp *g_edf6ml_winmm_target_31(%rip)
.L_edf6ml_winmm_slow_31:
  movl $31, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_32
.extern g_edf6ml_winmm_target_32
edf6ml_winmm_stub_32:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_32
  jmp *g_edf6ml_winmm_target_32(%rip)
.L_edf6ml_winmm_slow_32:
  movl $32, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_33
.extern g_edf6ml_winmm_target_33
edf6ml_winmm_stub_33:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_33
  jmp *g_edf6ml_winmm_target_33(%rip)
.L_edf6ml_winmm_slow_33:
  movl $33, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_34
.extern g_edf6ml_winmm_target_34
edf6ml_winmm_stub_34:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_34
  jmp *g_edf6ml_winmm_target_34(%rip)
.L_edf6ml_winmm_slow_34:
  movl $34, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_35
.extern g_edf6ml_winmm_target_35
edf6ml_winmm_stub_35:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_35
  jmp *g_edf6ml_winmm_target_35(%rip)
.L_edf6ml_winmm_slow_35:
  movl $35, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_36
.extern g_edf6ml_winmm_target_36
edf6ml_winmm_stub_36:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_36
  jmp *g_edf6ml_winmm_target_36(%rip)
.L_edf6ml_winmm_slow_36:
  movl $36, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_37
.extern g_edf6ml_winmm_target_37
edf6ml_winmm_stub_37:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_37
  jmp *g_edf6ml_winmm_target_37(%rip)
.L_edf6ml_winmm_slow_37:
  movl $37, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_38
.extern g_edf6ml_winmm_target_38
edf6ml_winmm_stub_38:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_38
  jmp *g_edf6ml_winmm_target_38(%rip)
.L_edf6ml_winmm_slow_38:
  movl $38, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_39
.extern g_edf6ml_winmm_target_39
edf6ml_winmm_stub_39:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_39
  jmp *g_edf6ml_winmm_target_39(%rip)
.L_edf6ml_winmm_slow_39:
  movl $39, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_40
.extern g_edf6ml_winmm_target_40
edf6ml_winmm_stub_40:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_40
  jmp *g_edf6ml_winmm_target_40(%rip)
.L_edf6ml_winmm_slow_40:
  movl $40, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_41
.extern g_edf6ml_winmm_target_41
edf6ml_winmm_stub_41:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_41
  jmp *g_edf6ml_winmm_target_41(%rip)
.L_edf6ml_winmm_slow_41:
  movl $41, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_42
.extern g_edf6ml_winmm_target_42
edf6ml_winmm_stub_42:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_42
  jmp *g_edf6ml_winmm_target_42(%rip)
.L_edf6ml_winmm_slow_42:
  movl $42, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_43
.extern g_edf6ml_winmm_target_43
edf6ml_winmm_stub_43:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_43
  jmp *g_edf6ml_winmm_target_43(%rip)
.L_edf6ml_winmm_slow_43:
  movl $43, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_44
.extern g_edf6ml_winmm_target_44
edf6ml_winmm_stub_44:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_44
  jmp *g_edf6ml_winmm_target_44(%rip)
.L_edf6ml_winmm_slow_44:
  movl $44, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_45
.extern g_edf6ml_winmm_target_45
edf6ml_winmm_stub_45:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_45
  jmp *g_edf6ml_winmm_target_45(%rip)
.L_edf6ml_winmm_slow_45:
  movl $45, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_46
.extern g_edf6ml_winmm_target_46
edf6ml_winmm_stub_46:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_46
  jmp *g_edf6ml_winmm_target_46(%rip)
.L_edf6ml_winmm_slow_46:
  movl $46, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_47
.extern g_edf6ml_winmm_target_47
edf6ml_winmm_stub_47:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_47
  jmp *g_edf6ml_winmm_target_47(%rip)
.L_edf6ml_winmm_slow_47:
  movl $47, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_48
.extern g_edf6ml_winmm_target_48
edf6ml_winmm_stub_48:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_48
  jmp *g_edf6ml_winmm_target_48(%rip)
.L_edf6ml_winmm_slow_48:
  movl $48, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_49
.extern g_edf6ml_winmm_target_49
edf6ml_winmm_stub_49:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_49
  jmp *g_edf6ml_winmm_target_49(%rip)
.L_edf6ml_winmm_slow_49:
  movl $49, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_50
.extern g_edf6ml_winmm_target_50
edf6ml_winmm_stub_50:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_50
  jmp *g_edf6ml_winmm_target_50(%rip)
.L_edf6ml_winmm_slow_50:
  movl $50, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_51
.extern g_edf6ml_winmm_target_51
edf6ml_winmm_stub_51:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_51
  jmp *g_edf6ml_winmm_target_51(%rip)
.L_edf6ml_winmm_slow_51:
  movl $51, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_52
.extern g_edf6ml_winmm_target_52
edf6ml_winmm_stub_52:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_52
  jmp *g_edf6ml_winmm_target_52(%rip)
.L_edf6ml_winmm_slow_52:
  movl $52, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_53
.extern g_edf6ml_winmm_target_53
edf6ml_winmm_stub_53:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_53
  jmp *g_edf6ml_winmm_target_53(%rip)
.L_edf6ml_winmm_slow_53:
  movl $53, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_54
.extern g_edf6ml_winmm_target_54
edf6ml_winmm_stub_54:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_54
  jmp *g_edf6ml_winmm_target_54(%rip)
.L_edf6ml_winmm_slow_54:
  movl $54, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_55
.extern g_edf6ml_winmm_target_55
edf6ml_winmm_stub_55:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_55
  jmp *g_edf6ml_winmm_target_55(%rip)
.L_edf6ml_winmm_slow_55:
  movl $55, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_56
.extern g_edf6ml_winmm_target_56
edf6ml_winmm_stub_56:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_56
  jmp *g_edf6ml_winmm_target_56(%rip)
.L_edf6ml_winmm_slow_56:
  movl $56, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_57
.extern g_edf6ml_winmm_target_57
edf6ml_winmm_stub_57:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_57
  jmp *g_edf6ml_winmm_target_57(%rip)
.L_edf6ml_winmm_slow_57:
  movl $57, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_58
.extern g_edf6ml_winmm_target_58
edf6ml_winmm_stub_58:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_58
  jmp *g_edf6ml_winmm_target_58(%rip)
.L_edf6ml_winmm_slow_58:
  movl $58, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_59
.extern g_edf6ml_winmm_target_59
edf6ml_winmm_stub_59:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_59
  jmp *g_edf6ml_winmm_target_59(%rip)
.L_edf6ml_winmm_slow_59:
  movl $59, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_60
.extern g_edf6ml_winmm_target_60
edf6ml_winmm_stub_60:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_60
  jmp *g_edf6ml_winmm_target_60(%rip)
.L_edf6ml_winmm_slow_60:
  movl $60, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_61
.extern g_edf6ml_winmm_target_61
edf6ml_winmm_stub_61:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_61
  jmp *g_edf6ml_winmm_target_61(%rip)
.L_edf6ml_winmm_slow_61:
  movl $61, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_62
.extern g_edf6ml_winmm_target_62
edf6ml_winmm_stub_62:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_62
  jmp *g_edf6ml_winmm_target_62(%rip)
.L_edf6ml_winmm_slow_62:
  movl $62, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_63
.extern g_edf6ml_winmm_target_63
edf6ml_winmm_stub_63:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_63
  jmp *g_edf6ml_winmm_target_63(%rip)
.L_edf6ml_winmm_slow_63:
  movl $63, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_64
.extern g_edf6ml_winmm_target_64
edf6ml_winmm_stub_64:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_64
  jmp *g_edf6ml_winmm_target_64(%rip)
.L_edf6ml_winmm_slow_64:
  movl $64, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_65
.extern g_edf6ml_winmm_target_65
edf6ml_winmm_stub_65:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_65
  jmp *g_edf6ml_winmm_target_65(%rip)
.L_edf6ml_winmm_slow_65:
  movl $65, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_66
.extern g_edf6ml_winmm_target_66
edf6ml_winmm_stub_66:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_66
  jmp *g_edf6ml_winmm_target_66(%rip)
.L_edf6ml_winmm_slow_66:
  movl $66, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_67
.extern g_edf6ml_winmm_target_67
edf6ml_winmm_stub_67:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_67
  jmp *g_edf6ml_winmm_target_67(%rip)
.L_edf6ml_winmm_slow_67:
  movl $67, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_68
.extern g_edf6ml_winmm_target_68
edf6ml_winmm_stub_68:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_68
  jmp *g_edf6ml_winmm_target_68(%rip)
.L_edf6ml_winmm_slow_68:
  movl $68, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_69
.extern g_edf6ml_winmm_target_69
edf6ml_winmm_stub_69:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_69
  jmp *g_edf6ml_winmm_target_69(%rip)
.L_edf6ml_winmm_slow_69:
  movl $69, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_70
.extern g_edf6ml_winmm_target_70
edf6ml_winmm_stub_70:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_70
  jmp *g_edf6ml_winmm_target_70(%rip)
.L_edf6ml_winmm_slow_70:
  movl $70, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_71
.extern g_edf6ml_winmm_target_71
edf6ml_winmm_stub_71:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_71
  jmp *g_edf6ml_winmm_target_71(%rip)
.L_edf6ml_winmm_slow_71:
  movl $71, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_72
.extern g_edf6ml_winmm_target_72
edf6ml_winmm_stub_72:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_72
  jmp *g_edf6ml_winmm_target_72(%rip)
.L_edf6ml_winmm_slow_72:
  movl $72, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_73
.extern g_edf6ml_winmm_target_73
edf6ml_winmm_stub_73:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_73
  jmp *g_edf6ml_winmm_target_73(%rip)
.L_edf6ml_winmm_slow_73:
  movl $73, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_74
.extern g_edf6ml_winmm_target_74
edf6ml_winmm_stub_74:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_74
  jmp *g_edf6ml_winmm_target_74(%rip)
.L_edf6ml_winmm_slow_74:
  movl $74, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_75
.extern g_edf6ml_winmm_target_75
edf6ml_winmm_stub_75:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_75
  jmp *g_edf6ml_winmm_target_75(%rip)
.L_edf6ml_winmm_slow_75:
  movl $75, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_76
.extern g_edf6ml_winmm_target_76
edf6ml_winmm_stub_76:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_76
  jmp *g_edf6ml_winmm_target_76(%rip)
.L_edf6ml_winmm_slow_76:
  movl $76, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_77
.extern g_edf6ml_winmm_target_77
edf6ml_winmm_stub_77:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_77
  jmp *g_edf6ml_winmm_target_77(%rip)
.L_edf6ml_winmm_slow_77:
  movl $77, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_78
.extern g_edf6ml_winmm_target_78
edf6ml_winmm_stub_78:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_78
  jmp *g_edf6ml_winmm_target_78(%rip)
.L_edf6ml_winmm_slow_78:
  movl $78, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_79
.extern g_edf6ml_winmm_target_79
edf6ml_winmm_stub_79:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_79
  jmp *g_edf6ml_winmm_target_79(%rip)
.L_edf6ml_winmm_slow_79:
  movl $79, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_80
.extern g_edf6ml_winmm_target_80
edf6ml_winmm_stub_80:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_80
  jmp *g_edf6ml_winmm_target_80(%rip)
.L_edf6ml_winmm_slow_80:
  movl $80, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_81
.extern g_edf6ml_winmm_target_81
edf6ml_winmm_stub_81:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_81
  jmp *g_edf6ml_winmm_target_81(%rip)
.L_edf6ml_winmm_slow_81:
  movl $81, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_82
.extern g_edf6ml_winmm_target_82
edf6ml_winmm_stub_82:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_82
  jmp *g_edf6ml_winmm_target_82(%rip)
.L_edf6ml_winmm_slow_82:
  movl $82, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_83
.extern g_edf6ml_winmm_target_83
edf6ml_winmm_stub_83:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_83
  jmp *g_edf6ml_winmm_target_83(%rip)
.L_edf6ml_winmm_slow_83:
  movl $83, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_84
.extern g_edf6ml_winmm_target_84
edf6ml_winmm_stub_84:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_84
  jmp *g_edf6ml_winmm_target_84(%rip)
.L_edf6ml_winmm_slow_84:
  movl $84, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_85
.extern g_edf6ml_winmm_target_85
edf6ml_winmm_stub_85:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_85
  jmp *g_edf6ml_winmm_target_85(%rip)
.L_edf6ml_winmm_slow_85:
  movl $85, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_86
.extern g_edf6ml_winmm_target_86
edf6ml_winmm_stub_86:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_86
  jmp *g_edf6ml_winmm_target_86(%rip)
.L_edf6ml_winmm_slow_86:
  movl $86, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_87
.extern g_edf6ml_winmm_target_87
edf6ml_winmm_stub_87:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_87
  jmp *g_edf6ml_winmm_target_87(%rip)
.L_edf6ml_winmm_slow_87:
  movl $87, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_88
.extern g_edf6ml_winmm_target_88
edf6ml_winmm_stub_88:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_88
  jmp *g_edf6ml_winmm_target_88(%rip)
.L_edf6ml_winmm_slow_88:
  movl $88, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_89
.extern g_edf6ml_winmm_target_89
edf6ml_winmm_stub_89:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_89
  jmp *g_edf6ml_winmm_target_89(%rip)
.L_edf6ml_winmm_slow_89:
  movl $89, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_90
.extern g_edf6ml_winmm_target_90
edf6ml_winmm_stub_90:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_90
  jmp *g_edf6ml_winmm_target_90(%rip)
.L_edf6ml_winmm_slow_90:
  movl $90, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_91
.extern g_edf6ml_winmm_target_91
edf6ml_winmm_stub_91:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_91
  jmp *g_edf6ml_winmm_target_91(%rip)
.L_edf6ml_winmm_slow_91:
  movl $91, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_92
.extern g_edf6ml_winmm_target_92
edf6ml_winmm_stub_92:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_92
  jmp *g_edf6ml_winmm_target_92(%rip)
.L_edf6ml_winmm_slow_92:
  movl $92, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_93
.extern g_edf6ml_winmm_target_93
edf6ml_winmm_stub_93:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_93
  jmp *g_edf6ml_winmm_target_93(%rip)
.L_edf6ml_winmm_slow_93:
  movl $93, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_94
.extern g_edf6ml_winmm_target_94
edf6ml_winmm_stub_94:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_94
  jmp *g_edf6ml_winmm_target_94(%rip)
.L_edf6ml_winmm_slow_94:
  movl $94, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_95
.extern g_edf6ml_winmm_target_95
edf6ml_winmm_stub_95:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_95
  jmp *g_edf6ml_winmm_target_95(%rip)
.L_edf6ml_winmm_slow_95:
  movl $95, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_96
.extern g_edf6ml_winmm_target_96
edf6ml_winmm_stub_96:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_96
  jmp *g_edf6ml_winmm_target_96(%rip)
.L_edf6ml_winmm_slow_96:
  movl $96, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_97
.extern g_edf6ml_winmm_target_97
edf6ml_winmm_stub_97:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_97
  jmp *g_edf6ml_winmm_target_97(%rip)
.L_edf6ml_winmm_slow_97:
  movl $97, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_98
.extern g_edf6ml_winmm_target_98
edf6ml_winmm_stub_98:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_98
  jmp *g_edf6ml_winmm_target_98(%rip)
.L_edf6ml_winmm_slow_98:
  movl $98, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_99
.extern g_edf6ml_winmm_target_99
edf6ml_winmm_stub_99:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_99
  jmp *g_edf6ml_winmm_target_99(%rip)
.L_edf6ml_winmm_slow_99:
  movl $99, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_100
.extern g_edf6ml_winmm_target_100
edf6ml_winmm_stub_100:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_100
  jmp *g_edf6ml_winmm_target_100(%rip)
.L_edf6ml_winmm_slow_100:
  movl $100, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_101
.extern g_edf6ml_winmm_target_101
edf6ml_winmm_stub_101:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_101
  jmp *g_edf6ml_winmm_target_101(%rip)
.L_edf6ml_winmm_slow_101:
  movl $101, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_102
.extern g_edf6ml_winmm_target_102
edf6ml_winmm_stub_102:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_102
  jmp *g_edf6ml_winmm_target_102(%rip)
.L_edf6ml_winmm_slow_102:
  movl $102, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_103
.extern g_edf6ml_winmm_target_103
edf6ml_winmm_stub_103:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_103
  jmp *g_edf6ml_winmm_target_103(%rip)
.L_edf6ml_winmm_slow_103:
  movl $103, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_104
.extern g_edf6ml_winmm_target_104
edf6ml_winmm_stub_104:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_104
  jmp *g_edf6ml_winmm_target_104(%rip)
.L_edf6ml_winmm_slow_104:
  movl $104, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_105
.extern g_edf6ml_winmm_target_105
edf6ml_winmm_stub_105:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_105
  jmp *g_edf6ml_winmm_target_105(%rip)
.L_edf6ml_winmm_slow_105:
  movl $105, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_106
.extern g_edf6ml_winmm_target_106
edf6ml_winmm_stub_106:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_106
  jmp *g_edf6ml_winmm_target_106(%rip)
.L_edf6ml_winmm_slow_106:
  movl $106, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_107
.extern g_edf6ml_winmm_target_107
edf6ml_winmm_stub_107:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_107
  jmp *g_edf6ml_winmm_target_107(%rip)
.L_edf6ml_winmm_slow_107:
  movl $107, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_108
.extern g_edf6ml_winmm_target_108
edf6ml_winmm_stub_108:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_108
  jmp *g_edf6ml_winmm_target_108(%rip)
.L_edf6ml_winmm_slow_108:
  movl $108, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_109
.extern g_edf6ml_winmm_target_109
edf6ml_winmm_stub_109:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_109
  jmp *g_edf6ml_winmm_target_109(%rip)
.L_edf6ml_winmm_slow_109:
  movl $109, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_110
.extern g_edf6ml_winmm_target_110
edf6ml_winmm_stub_110:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_110
  jmp *g_edf6ml_winmm_target_110(%rip)
.L_edf6ml_winmm_slow_110:
  movl $110, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_111
.extern g_edf6ml_winmm_target_111
edf6ml_winmm_stub_111:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_111
  jmp *g_edf6ml_winmm_target_111(%rip)
.L_edf6ml_winmm_slow_111:
  movl $111, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_112
.extern g_edf6ml_winmm_target_112
edf6ml_winmm_stub_112:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_112
  jmp *g_edf6ml_winmm_target_112(%rip)
.L_edf6ml_winmm_slow_112:
  movl $112, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_113
.extern g_edf6ml_winmm_target_113
edf6ml_winmm_stub_113:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_113
  jmp *g_edf6ml_winmm_target_113(%rip)
.L_edf6ml_winmm_slow_113:
  movl $113, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_114
.extern g_edf6ml_winmm_target_114
edf6ml_winmm_stub_114:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_114
  jmp *g_edf6ml_winmm_target_114(%rip)
.L_edf6ml_winmm_slow_114:
  movl $114, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_115
.extern g_edf6ml_winmm_target_115
edf6ml_winmm_stub_115:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_115
  jmp *g_edf6ml_winmm_target_115(%rip)
.L_edf6ml_winmm_slow_115:
  movl $115, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_116
.extern g_edf6ml_winmm_target_116
edf6ml_winmm_stub_116:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_116
  jmp *g_edf6ml_winmm_target_116(%rip)
.L_edf6ml_winmm_slow_116:
  movl $116, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_117
.extern g_edf6ml_winmm_target_117
edf6ml_winmm_stub_117:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_117
  jmp *g_edf6ml_winmm_target_117(%rip)
.L_edf6ml_winmm_slow_117:
  movl $117, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_118
.extern g_edf6ml_winmm_target_118
edf6ml_winmm_stub_118:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_118
  jmp *g_edf6ml_winmm_target_118(%rip)
.L_edf6ml_winmm_slow_118:
  movl $118, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_119
.extern g_edf6ml_winmm_target_119
edf6ml_winmm_stub_119:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_119
  jmp *g_edf6ml_winmm_target_119(%rip)
.L_edf6ml_winmm_slow_119:
  movl $119, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_120
.extern g_edf6ml_winmm_target_120
edf6ml_winmm_stub_120:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_120
  jmp *g_edf6ml_winmm_target_120(%rip)
.L_edf6ml_winmm_slow_120:
  movl $120, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_121
.extern g_edf6ml_winmm_target_121
edf6ml_winmm_stub_121:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_121
  jmp *g_edf6ml_winmm_target_121(%rip)
.L_edf6ml_winmm_slow_121:
  movl $121, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_122
.extern g_edf6ml_winmm_target_122
edf6ml_winmm_stub_122:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_122
  jmp *g_edf6ml_winmm_target_122(%rip)
.L_edf6ml_winmm_slow_122:
  movl $122, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_123
.extern g_edf6ml_winmm_target_123
edf6ml_winmm_stub_123:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_123
  jmp *g_edf6ml_winmm_target_123(%rip)
.L_edf6ml_winmm_slow_123:
  movl $123, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_124
.extern g_edf6ml_winmm_target_124
edf6ml_winmm_stub_124:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_124
  jmp *g_edf6ml_winmm_target_124(%rip)
.L_edf6ml_winmm_slow_124:
  movl $124, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_125
.extern g_edf6ml_winmm_target_125
edf6ml_winmm_stub_125:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_125
  jmp *g_edf6ml_winmm_target_125(%rip)
.L_edf6ml_winmm_slow_125:
  movl $125, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_126
.extern g_edf6ml_winmm_target_126
edf6ml_winmm_stub_126:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_126
  jmp *g_edf6ml_winmm_target_126(%rip)
.L_edf6ml_winmm_slow_126:
  movl $126, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_127
.extern g_edf6ml_winmm_target_127
edf6ml_winmm_stub_127:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_127
  jmp *g_edf6ml_winmm_target_127(%rip)
.L_edf6ml_winmm_slow_127:
  movl $127, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_128
.extern g_edf6ml_winmm_target_128
edf6ml_winmm_stub_128:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_128
  jmp *g_edf6ml_winmm_target_128(%rip)
.L_edf6ml_winmm_slow_128:
  movl $128, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_129
.extern g_edf6ml_winmm_target_129
edf6ml_winmm_stub_129:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_129
  jmp *g_edf6ml_winmm_target_129(%rip)
.L_edf6ml_winmm_slow_129:
  movl $129, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_130
.extern g_edf6ml_winmm_target_130
edf6ml_winmm_stub_130:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_130
  jmp *g_edf6ml_winmm_target_130(%rip)
.L_edf6ml_winmm_slow_130:
  movl $130, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_131
.extern g_edf6ml_winmm_target_131
edf6ml_winmm_stub_131:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_131
  jmp *g_edf6ml_winmm_target_131(%rip)
.L_edf6ml_winmm_slow_131:
  movl $131, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_132
.extern g_edf6ml_winmm_target_132
edf6ml_winmm_stub_132:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_132
  jmp *g_edf6ml_winmm_target_132(%rip)
.L_edf6ml_winmm_slow_132:
  movl $132, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_133
.extern g_edf6ml_winmm_target_133
edf6ml_winmm_stub_133:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_133
  jmp *g_edf6ml_winmm_target_133(%rip)
.L_edf6ml_winmm_slow_133:
  movl $133, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_134
.extern g_edf6ml_winmm_target_134
edf6ml_winmm_stub_134:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_134
  jmp *g_edf6ml_winmm_target_134(%rip)
.L_edf6ml_winmm_slow_134:
  movl $134, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_135
.extern g_edf6ml_winmm_target_135
edf6ml_winmm_stub_135:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_135
  jmp *g_edf6ml_winmm_target_135(%rip)
.L_edf6ml_winmm_slow_135:
  movl $135, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_136
.extern g_edf6ml_winmm_target_136
edf6ml_winmm_stub_136:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_136
  jmp *g_edf6ml_winmm_target_136(%rip)
.L_edf6ml_winmm_slow_136:
  movl $136, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_137
.extern g_edf6ml_winmm_target_137
edf6ml_winmm_stub_137:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_137
  jmp *g_edf6ml_winmm_target_137(%rip)
.L_edf6ml_winmm_slow_137:
  movl $137, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_138
.extern g_edf6ml_winmm_target_138
edf6ml_winmm_stub_138:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_138
  jmp *g_edf6ml_winmm_target_138(%rip)
.L_edf6ml_winmm_slow_138:
  movl $138, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_139
.extern g_edf6ml_winmm_target_139
edf6ml_winmm_stub_139:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_139
  jmp *g_edf6ml_winmm_target_139(%rip)
.L_edf6ml_winmm_slow_139:
  movl $139, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_140
.extern g_edf6ml_winmm_target_140
edf6ml_winmm_stub_140:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_140
  jmp *g_edf6ml_winmm_target_140(%rip)
.L_edf6ml_winmm_slow_140:
  movl $140, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_141
.extern g_edf6ml_winmm_target_141
edf6ml_winmm_stub_141:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_141
  jmp *g_edf6ml_winmm_target_141(%rip)
.L_edf6ml_winmm_slow_141:
  movl $141, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_142
.extern g_edf6ml_winmm_target_142
edf6ml_winmm_stub_142:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_142
  jmp *g_edf6ml_winmm_target_142(%rip)
.L_edf6ml_winmm_slow_142:
  movl $142, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_143
.extern g_edf6ml_winmm_target_143
edf6ml_winmm_stub_143:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_143
  jmp *g_edf6ml_winmm_target_143(%rip)
.L_edf6ml_winmm_slow_143:
  movl $143, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_144
.extern g_edf6ml_winmm_target_144
edf6ml_winmm_stub_144:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_144
  jmp *g_edf6ml_winmm_target_144(%rip)
.L_edf6ml_winmm_slow_144:
  movl $144, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_145
.extern g_edf6ml_winmm_target_145
edf6ml_winmm_stub_145:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_145
  jmp *g_edf6ml_winmm_target_145(%rip)
.L_edf6ml_winmm_slow_145:
  movl $145, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_146
.extern g_edf6ml_winmm_target_146
edf6ml_winmm_stub_146:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_146
  jmp *g_edf6ml_winmm_target_146(%rip)
.L_edf6ml_winmm_slow_146:
  movl $146, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_147
.extern g_edf6ml_winmm_target_147
edf6ml_winmm_stub_147:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_147
  jmp *g_edf6ml_winmm_target_147(%rip)
.L_edf6ml_winmm_slow_147:
  movl $147, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_148
.extern g_edf6ml_winmm_target_148
edf6ml_winmm_stub_148:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_148
  jmp *g_edf6ml_winmm_target_148(%rip)
.L_edf6ml_winmm_slow_148:
  movl $148, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_149
.extern g_edf6ml_winmm_target_149
edf6ml_winmm_stub_149:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_149
  jmp *g_edf6ml_winmm_target_149(%rip)
.L_edf6ml_winmm_slow_149:
  movl $149, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_150
.extern g_edf6ml_winmm_target_150
edf6ml_winmm_stub_150:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_150
  jmp *g_edf6ml_winmm_target_150(%rip)
.L_edf6ml_winmm_slow_150:
  movl $150, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_151
.extern g_edf6ml_winmm_target_151
edf6ml_winmm_stub_151:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_151
  jmp *g_edf6ml_winmm_target_151(%rip)
.L_edf6ml_winmm_slow_151:
  movl $151, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_152
.extern g_edf6ml_winmm_target_152
edf6ml_winmm_stub_152:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_152
  jmp *g_edf6ml_winmm_target_152(%rip)
.L_edf6ml_winmm_slow_152:
  movl $152, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_153
.extern g_edf6ml_winmm_target_153
edf6ml_winmm_stub_153:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_153
  jmp *g_edf6ml_winmm_target_153(%rip)
.L_edf6ml_winmm_slow_153:
  movl $153, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_154
.extern g_edf6ml_winmm_target_154
edf6ml_winmm_stub_154:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_154
  jmp *g_edf6ml_winmm_target_154(%rip)
.L_edf6ml_winmm_slow_154:
  movl $154, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_155
.extern g_edf6ml_winmm_target_155
edf6ml_winmm_stub_155:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_155
  jmp *g_edf6ml_winmm_target_155(%rip)
.L_edf6ml_winmm_slow_155:
  movl $155, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_156
.extern g_edf6ml_winmm_target_156
edf6ml_winmm_stub_156:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_156
  jmp *g_edf6ml_winmm_target_156(%rip)
.L_edf6ml_winmm_slow_156:
  movl $156, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_157
.extern g_edf6ml_winmm_target_157
edf6ml_winmm_stub_157:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_157
  jmp *g_edf6ml_winmm_target_157(%rip)
.L_edf6ml_winmm_slow_157:
  movl $157, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_158
.extern g_edf6ml_winmm_target_158
edf6ml_winmm_stub_158:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_158
  jmp *g_edf6ml_winmm_target_158(%rip)
.L_edf6ml_winmm_slow_158:
  movl $158, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_159
.extern g_edf6ml_winmm_target_159
edf6ml_winmm_stub_159:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_159
  jmp *g_edf6ml_winmm_target_159(%rip)
.L_edf6ml_winmm_slow_159:
  movl $159, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_160
.extern g_edf6ml_winmm_target_160
edf6ml_winmm_stub_160:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_160
  jmp *g_edf6ml_winmm_target_160(%rip)
.L_edf6ml_winmm_slow_160:
  movl $160, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_161
.extern g_edf6ml_winmm_target_161
edf6ml_winmm_stub_161:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_161
  jmp *g_edf6ml_winmm_target_161(%rip)
.L_edf6ml_winmm_slow_161:
  movl $161, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_162
.extern g_edf6ml_winmm_target_162
edf6ml_winmm_stub_162:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_162
  jmp *g_edf6ml_winmm_target_162(%rip)
.L_edf6ml_winmm_slow_162:
  movl $162, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_163
.extern g_edf6ml_winmm_target_163
edf6ml_winmm_stub_163:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_163
  jmp *g_edf6ml_winmm_target_163(%rip)
.L_edf6ml_winmm_slow_163:
  movl $163, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_164
.extern g_edf6ml_winmm_target_164
edf6ml_winmm_stub_164:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_164
  jmp *g_edf6ml_winmm_target_164(%rip)
.L_edf6ml_winmm_slow_164:
  movl $164, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_165
.extern g_edf6ml_winmm_target_165
edf6ml_winmm_stub_165:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_165
  jmp *g_edf6ml_winmm_target_165(%rip)
.L_edf6ml_winmm_slow_165:
  movl $165, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_166
.extern g_edf6ml_winmm_target_166
edf6ml_winmm_stub_166:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_166
  jmp *g_edf6ml_winmm_target_166(%rip)
.L_edf6ml_winmm_slow_166:
  movl $166, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_167
.extern g_edf6ml_winmm_target_167
edf6ml_winmm_stub_167:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_167
  jmp *g_edf6ml_winmm_target_167(%rip)
.L_edf6ml_winmm_slow_167:
  movl $167, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_168
.extern g_edf6ml_winmm_target_168
edf6ml_winmm_stub_168:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_168
  jmp *g_edf6ml_winmm_target_168(%rip)
.L_edf6ml_winmm_slow_168:
  movl $168, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_169
.extern g_edf6ml_winmm_target_169
edf6ml_winmm_stub_169:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_169
  jmp *g_edf6ml_winmm_target_169(%rip)
.L_edf6ml_winmm_slow_169:
  movl $169, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_170
.extern g_edf6ml_winmm_target_170
edf6ml_winmm_stub_170:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_170
  jmp *g_edf6ml_winmm_target_170(%rip)
.L_edf6ml_winmm_slow_170:
  movl $170, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_171
.extern g_edf6ml_winmm_target_171
edf6ml_winmm_stub_171:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_171
  jmp *g_edf6ml_winmm_target_171(%rip)
.L_edf6ml_winmm_slow_171:
  movl $171, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_172
.extern g_edf6ml_winmm_target_172
edf6ml_winmm_stub_172:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_172
  jmp *g_edf6ml_winmm_target_172(%rip)
.L_edf6ml_winmm_slow_172:
  movl $172, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_173
.extern g_edf6ml_winmm_target_173
edf6ml_winmm_stub_173:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_173
  jmp *g_edf6ml_winmm_target_173(%rip)
.L_edf6ml_winmm_slow_173:
  movl $173, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_174
.extern g_edf6ml_winmm_target_174
edf6ml_winmm_stub_174:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_174
  jmp *g_edf6ml_winmm_target_174(%rip)
.L_edf6ml_winmm_slow_174:
  movl $174, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_175
.extern g_edf6ml_winmm_target_175
edf6ml_winmm_stub_175:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_175
  jmp *g_edf6ml_winmm_target_175(%rip)
.L_edf6ml_winmm_slow_175:
  movl $175, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_176
.extern g_edf6ml_winmm_target_176
edf6ml_winmm_stub_176:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_176
  jmp *g_edf6ml_winmm_target_176(%rip)
.L_edf6ml_winmm_slow_176:
  movl $176, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_177
.extern g_edf6ml_winmm_target_177
edf6ml_winmm_stub_177:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_177
  jmp *g_edf6ml_winmm_target_177(%rip)
.L_edf6ml_winmm_slow_177:
  movl $177, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_178
.extern g_edf6ml_winmm_target_178
edf6ml_winmm_stub_178:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_178
  jmp *g_edf6ml_winmm_target_178(%rip)
.L_edf6ml_winmm_slow_178:
  movl $178, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_179
.extern g_edf6ml_winmm_target_179
edf6ml_winmm_stub_179:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_179
  jmp *g_edf6ml_winmm_target_179(%rip)
.L_edf6ml_winmm_slow_179:
  movl $179, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

.globl edf6ml_winmm_stub_180
.extern g_edf6ml_winmm_target_180
edf6ml_winmm_stub_180:
  cmpl $2, g_edf6ml_winmm_proxy_state(%rip)
  jne .L_edf6ml_winmm_slow_180
  jmp *g_edf6ml_winmm_target_180(%rip)
.L_edf6ml_winmm_slow_180:
  movl $180, %r10d
  jmp edf6ml_winmm_proxy_slow_dispatch

