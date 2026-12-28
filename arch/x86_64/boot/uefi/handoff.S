.text
.global aios_uefi_jump_kernel
.type aios_uefi_jump_kernel,@function
/* SysV inputs: RDI=entry, RSI=boot-info. Kernel ABI: RDI=boot-info. */
aios_uefi_jump_kernel:
    movq %rdi, %rax
    movq %rsi, %rdi
    jmp *%rax
.size aios_uefi_jump_kernel, .-aios_uefi_jump_kernel
