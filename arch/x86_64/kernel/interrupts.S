/*
 * Exception entry stubs. The common path saves all general-purpose registers
 * and passes a stable frame pointer to the C diagnostic handler.
 */
.section .text,"ax",@progbits
.code64

.extern aios_x86_64_exception_dispatch

.macro ISR_NOERR number
.global aios_isr\number
.type aios_isr\number,@function
aios_isr\number:
    pushq $0
    pushq $\number
    jmp aios_isr_common
.size aios_isr\number, .-aios_isr\number
.endm

.macro ISR_ERR number
.global aios_isr\number
.type aios_isr\number,@function
aios_isr\number:
    pushq $\number
    jmp aios_isr_common
.size aios_isr\number, .-aios_isr\number
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

.global aios_isr_unexpected
.type aios_isr_unexpected,@function
aios_isr_unexpected:
    pushq $0
    pushq $255
    jmp aios_isr_common
.size aios_isr_unexpected, .-aios_isr_unexpected

.type aios_isr_common,@function
aios_isr_common:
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

    movq %rsp, %rdi
    andq $-16, %rsp
    call aios_x86_64_exception_dispatch

1:
    cli
    hlt
    jmp 1b
.size aios_isr_common, .-aios_isr_common

.section .note.GNU-stack,"",@progbits
