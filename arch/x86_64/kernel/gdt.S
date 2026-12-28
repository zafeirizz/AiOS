/*
 * Install the AiOS kernel GDT and reload CS/data selectors.
 * Argument: pointer to a packed 10-byte GDTR operand.
 */
.section .text,"ax",@progbits
.code64
.global aios_gdt_load
.type aios_gdt_load,@function
aios_gdt_load:
    lgdt (%rdi)
    pushq $0x08
    leaq 1f(%rip), %rax
    pushq %rax
    lretq
1:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    xorw %ax, %ax
    movw %ax, %fs
    movw %ax, %gs
    ret
.size aios_gdt_load, .-aios_gdt_load

.section .note.GNU-stack,"",@progbits
