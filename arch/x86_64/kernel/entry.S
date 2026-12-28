/*
 * AiOS x86-64 kernel entry.
 *
 * Boot contract: the loader enters in 64-bit long mode, with paging enabled,
 * and passes aios_boot_info_t * in RDI. This entry installs its own stack.
 * The loader must identity-map the kernel image and this stack at entry.
 */
.section .text.boot,"ax",@progbits
.global _start
.type _start,@function
.extern aios_x86_64_kernel_main
_start:
    cli
    cld
    leaq aios_boot_stack_top(%rip), %rsp
    andq $-16, %rsp
    xorq %rbp, %rbp
    call aios_x86_64_kernel_main
1:
    cli
    hlt
    jmp 1b
.size _start, .-_start

.section .bss,"aw",@nobits
.balign 16
.global aios_boot_stack_bottom
aios_boot_stack_bottom:
    .skip 16384
.global aios_boot_stack_top
aios_boot_stack_top:
