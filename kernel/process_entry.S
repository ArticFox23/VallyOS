# x86-64, Microsoft ABI for calls into the freestanding kernel.
.text
.globl process_enter
process_enter:
    pushfq
    cli
    pushq %rbx
    pushq %rbp
    pushq %rdi
    pushq %rsi
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, process_kernel_rsp(%rip)
    movq %cr3, %rax
    movq %rax, process_kernel_cr3(%rip)
    fxsave64 process_kernel_fx(%rip)
    fxrstor64 (%r8)
    movq %rdx, %cr3
    movq %rcx, %rsp
    jmp process_restore

.globl process_syscall_entry
process_syscall_entry:
    pushq $0
    pushq $128
    jmp process_interrupt_common
.globl process_timer_entry
process_timer_entry:
    pushq $0
    pushq $32
    jmp process_interrupt_common

.globl process_exception_0
process_exception_0:
    pushq $0
    pushq $0
    jmp process_interrupt_common

.globl process_exception_1
process_exception_1:
    pushq $0
    pushq $1
    jmp process_interrupt_common

.globl process_exception_2
process_exception_2:
    pushq $0
    pushq $2
    jmp process_interrupt_common

.globl process_exception_3
process_exception_3:
    pushq $0
    pushq $3
    jmp process_interrupt_common

.globl process_exception_4
process_exception_4:
    pushq $0
    pushq $4
    jmp process_interrupt_common

.globl process_exception_5
process_exception_5:
    pushq $0
    pushq $5
    jmp process_interrupt_common

.globl process_exception_6
process_exception_6:
    pushq $0
    pushq $6
    jmp process_interrupt_common

.globl process_exception_7
process_exception_7:
    pushq $0
    pushq $7
    jmp process_interrupt_common

.globl process_exception_8
process_exception_8:
    pushq $8
    jmp process_interrupt_common

.globl process_exception_9
process_exception_9:
    pushq $0
    pushq $9
    jmp process_interrupt_common

.globl process_exception_10
process_exception_10:
    pushq $10
    jmp process_interrupt_common

.globl process_exception_11
process_exception_11:
    pushq $11
    jmp process_interrupt_common

.globl process_exception_12
process_exception_12:
    pushq $12
    jmp process_interrupt_common

.globl process_exception_13
process_exception_13:
    pushq $13
    jmp process_interrupt_common

.globl process_exception_14
process_exception_14:
    pushq $14
    jmp process_interrupt_common

.globl process_exception_15
process_exception_15:
    pushq $0
    pushq $15
    jmp process_interrupt_common

.globl process_exception_16
process_exception_16:
    pushq $0
    pushq $16
    jmp process_interrupt_common

.globl process_exception_17
process_exception_17:
    pushq $17
    jmp process_interrupt_common

.globl process_exception_18
process_exception_18:
    pushq $0
    pushq $18
    jmp process_interrupt_common

.globl process_exception_19
process_exception_19:
    pushq $0
    pushq $19
    jmp process_interrupt_common

.globl process_exception_20
process_exception_20:
    pushq $0
    pushq $20
    jmp process_interrupt_common

.globl process_exception_21
process_exception_21:
    pushq $21
    jmp process_interrupt_common

.globl process_exception_22
process_exception_22:
    pushq $0
    pushq $22
    jmp process_interrupt_common

.globl process_exception_23
process_exception_23:
    pushq $0
    pushq $23
    jmp process_interrupt_common

.globl process_exception_24
process_exception_24:
    pushq $0
    pushq $24
    jmp process_interrupt_common

.globl process_exception_25
process_exception_25:
    pushq $0
    pushq $25
    jmp process_interrupt_common

.globl process_exception_26
process_exception_26:
    pushq $0
    pushq $26
    jmp process_interrupt_common

.globl process_exception_27
process_exception_27:
    pushq $0
    pushq $27
    jmp process_interrupt_common

.globl process_exception_28
process_exception_28:
    pushq $0
    pushq $28
    jmp process_interrupt_common

.globl process_exception_29
process_exception_29:
    pushq $29
    jmp process_interrupt_common

.globl process_exception_30
process_exception_30:
    pushq $30
    jmp process_interrupt_common

.globl process_exception_31
process_exception_31:
    pushq $0
    pushq $31
    jmp process_interrupt_common

process_interrupt_common:
    cld
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rbp
    pushq %rsi
    pushq %rdi
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, %rcx
    andq $-16, %rsp
    subq $32, %rsp
    callq process_dispatch
    testq %rax, %rax
    jz process_return_kernel
    movq %rax, %rsp
process_restore:
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rdi
    popq %rsi
    popq %rbp
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax
    addq $16, %rsp
    iretq
process_return_kernel:
    movq process_kernel_cr3(%rip), %rax
    movq %rax, %cr3
    fxrstor64 process_kernel_fx(%rip)
    movq process_kernel_rsp(%rip), %rsp
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rsi
    popq %rdi
    popq %rbp
    popq %rbx
    popfq
    retq

# Position-independent demonstration program. Both processes see the same virtual
# addresses, backed by different pages. Syscalls use RAX, RSI and RDX.
.globl process_user_start
.globl process_user_end
process_user_start:
    movabsq $0x400000001000, %rdi
    movq $50, %r12
1:
    incq 8(%rdi)
    cmpq $1, (%rdi)
    jne 2f
    movq $4, %rax
    movq $2, %rsi
    movq 8(%rdi), %rdx
    int $0x80
    jmp 3f
2:
    movq $5, %rax
    int $0x80
    testq %rax, %rax
    jnz 3f
    movq %rdx, 16(%rdi)
3:
    movq $3, %rax
    movq $100, %rdx
    int $0x80
    decq %r12
    jnz 1b
    cmpq $2, (%rdi)
    jne 4f
    # Deliberately write to the read-only code page to demonstrate containment.
    movabsq $0x400000000000, %rax
    movq $1, (%rax)
4:
    movq $1, %rax
    int $0x80
    ud2
process_user_end:

# The editor owns its text buffer in a private, non-executable user page.
.globl process_editor_code_start
.globl process_editor_code_end
process_editor_code_start:
    movabsq $0x400000001000, %rdi
editor_loop:
    movq 16(%rdi), %rax
    cmpq $1, %rax
    je editor_insert
    cmpq $2, %rax
    je editor_back
    cmpq $3, %rax
    je editor_delete
    cmpq $4, %rax
    je editor_left
    cmpq $5, %rax
    je editor_right
    cmpq $6, %rax
    je editor_home
    cmpq $7, %rax
    je editor_end
    jmp editor_wait
editor_insert:
    movq (%rdi), %rcx
    cmpq $4031, %rcx
    jae editor_done
    movq 8(%rdi), %rsi
editor_shift_right:
    cmpq %rsi, %rcx
    jbe editor_put
    movb 63(%rdi,%rcx), %al
    movb %al, 64(%rdi,%rcx)
    decq %rcx
    jmp editor_shift_right
editor_put:
    movb 24(%rdi), %al
    movb %al, 64(%rdi,%rsi)
    incq 8(%rdi)
    incq (%rdi)
    jmp editor_done
editor_back:
    cmpq $0, 8(%rdi)
    je editor_done
    decq 8(%rdi)
    jmp editor_delete
editor_delete:
    movq 8(%rdi), %rsi
    movq (%rdi), %rcx
    cmpq %rcx, %rsi
    jae editor_done
editor_shift_left:
    incq %rsi
    cmpq %rcx, %rsi
    jae editor_deleted
    movb 64(%rdi,%rsi), %al
    movb %al, 63(%rdi,%rsi)
    jmp editor_shift_left
editor_deleted:
    decq (%rdi)
    jmp editor_done
editor_left:
    cmpq $0, 8(%rdi)
    je editor_done
    decq 8(%rdi)
    jmp editor_done
editor_right:
    movq 8(%rdi), %rsi
    cmpq (%rdi), %rsi
    jae editor_done
    incq 8(%rdi)
    jmp editor_done
editor_home:
    cmpq $0, 8(%rdi)
    je editor_done
    movq 8(%rdi), %rsi
    cmpb $10, 63(%rdi,%rsi)
    je editor_done
    decq 8(%rdi)
    jmp editor_home
editor_end:
    movq 8(%rdi), %rsi
    cmpq (%rdi), %rsi
    jae editor_done
    cmpb $10, 64(%rdi,%rsi)
    je editor_done
    incq 8(%rdi)
    jmp editor_end
editor_done:
    movq $0, 16(%rdi)
editor_wait:
    movq $6, %rax
    int $0x80
    jmp editor_loop
process_editor_code_end:

# Private calculator service. The kernel supplies bounded scalar requests.
.globl process_calc_code_start
.globl process_calc_code_end
process_calc_code_start:
    movabsq $0x400000001000,%rdi
calc_service_loop:
    movq 8(%rdi),%rax
    movq 16(%rdi),%rcx
    movq (%rdi),%r8
    cmpq $0,%r8
    je calc_service_add
    cmpq $1,%r8
    je calc_service_sub
    cmpq $2,%r8
    je calc_service_mul
    cmpq $3,%r8
    jne calc_service_error
    testq %rcx,%rcx
    jz calc_service_error
    xorq %rdx,%rdx
    divq %rcx
    jmp calc_service_done
calc_service_add:
    addq %rcx,%rax
    jc calc_service_error
    jmp calc_service_done
calc_service_sub:
    subq %rcx,%rax
    jmp calc_service_done
calc_service_mul:
    mulq %rcx
    testq %rdx,%rdx
    jnz calc_service_error
calc_service_done:
    movq %rax,24(%rdi)
    movq $0,32(%rdi)
    jmp calc_service_wait
calc_service_error:
    movq $1,32(%rdi)
calc_service_wait:
    movq $6,%rax
    int $0x80
    jmp calc_service_loop
process_calc_code_end:
