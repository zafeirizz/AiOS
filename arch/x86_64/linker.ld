OUTPUT_FORMAT(elf64-x86-64)
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

SECTIONS
{
    . = 0x00100000;
    .text ALIGN(4K) : {
        KEEP(*(.text.boot))
        *(.text .text.*)
    }
    .rodata ALIGN(4K) : { *(.rodata .rodata.*) }
    .data ALIGN(4K) : { *(.data .data.*) }
    .bss ALIGN(4K) : {
        *(COMMON)
        *(.bss .bss.*)
    }
    /DISCARD/ : { *(.comment) *(.eh_frame) *(.note*) }
}
