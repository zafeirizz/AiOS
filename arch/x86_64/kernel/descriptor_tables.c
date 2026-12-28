#include <stddef.h>
#include <stdint.h>
#include "../include/descriptor_tables.h"

#define GDT_KERNEL_CODE UINT64_C(0x00AF9A000000FFFF)
#define GDT_KERNEL_DATA UINT64_C(0x00CF92000000FFFF)
#define GDT_USER_DATA   UINT64_C(0x00CFF2000000FFFF)
#define GDT_USER_CODE   UINT64_C(0x00AFFA000000FFFF)
#define IDT_INTERRUPT_GATE 0x8Eu
#define TSS_SELECTOR 0x28u
#define KERNEL_CODE_SELECTOR 0x08u

typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} aios_tss64_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} aios_table_pointer_t;

typedef struct __attribute__((packed)) {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} aios_idt_gate_t;

_Static_assert(sizeof(aios_tss64_t) == 104, "x86-64 TSS layout");
_Static_assert(sizeof(aios_table_pointer_t) == 10, "x86-64 table pointer layout");
_Static_assert(sizeof(aios_idt_gate_t) == 16, "x86-64 IDT gate layout");

extern void aios_gdt_load(const aios_table_pointer_t *pointer);
extern void aios_isr_unexpected(void);
extern char aios_boot_stack_top[];

#define DECLARE_ISR(n) extern void aios_isr##n(void)
DECLARE_ISR(0);  DECLARE_ISR(1);  DECLARE_ISR(2);  DECLARE_ISR(3);
DECLARE_ISR(4);  DECLARE_ISR(5);  DECLARE_ISR(6);  DECLARE_ISR(7);
DECLARE_ISR(8);  DECLARE_ISR(9);  DECLARE_ISR(10); DECLARE_ISR(11);
DECLARE_ISR(12); DECLARE_ISR(13); DECLARE_ISR(14); DECLARE_ISR(15);
DECLARE_ISR(16); DECLARE_ISR(17); DECLARE_ISR(18); DECLARE_ISR(19);
DECLARE_ISR(20); DECLARE_ISR(21); DECLARE_ISR(22); DECLARE_ISR(23);
DECLARE_ISR(24); DECLARE_ISR(25); DECLARE_ISR(26); DECLARE_ISR(27);
DECLARE_ISR(28); DECLARE_ISR(29); DECLARE_ISR(30); DECLARE_ISR(31);

static uint64_t gdt[7] __attribute__((aligned(16)));
static aios_tss64_t tss;
static aios_idt_gate_t idt[256] __attribute__((aligned(16)));
static uint8_t double_fault_stack[16384] __attribute__((aligned(16)));

static void set_idt_gate(unsigned vector, void (*handler)(void), uint8_t ist) {
    uint64_t address = (uint64_t)(uintptr_t)handler;
    idt[vector].offset_low = (uint16_t)address;
    idt[vector].selector = KERNEL_CODE_SELECTOR;
    idt[vector].ist = (uint8_t)(ist & 0x7u);
    idt[vector].attributes = IDT_INTERRUPT_GATE;
    idt[vector].offset_middle = (uint16_t)(address >> 16);
    idt[vector].offset_high = (uint32_t)(address >> 32);
    idt[vector].reserved = 0;
}

static void install_tss_descriptor(void) {
    uint64_t base = (uint64_t)(uintptr_t)&tss;
    uint64_t limit = sizeof(tss) - 1;

    gdt[5] = (limit & UINT64_C(0xFFFF)) |
             ((base & UINT64_C(0xFFFFFF)) << 16) |
             (UINT64_C(0x89) << 40) |
             (((limit >> 16) & UINT64_C(0xF)) << 48) |
             (((base >> 24) & UINT64_C(0xFF)) << 56);
    gdt[6] = base >> 32;
}

void aios_descriptor_tables_init(void) {
    static void (*const exception_handlers[32])(void) = {
        aios_isr0, aios_isr1, aios_isr2, aios_isr3,
        aios_isr4, aios_isr5, aios_isr6, aios_isr7,
        aios_isr8, aios_isr9, aios_isr10, aios_isr11,
        aios_isr12, aios_isr13, aios_isr14, aios_isr15,
        aios_isr16, aios_isr17, aios_isr18, aios_isr19,
        aios_isr20, aios_isr21, aios_isr22, aios_isr23,
        aios_isr24, aios_isr25, aios_isr26, aios_isr27,
        aios_isr28, aios_isr29, aios_isr30, aios_isr31
    };
    aios_table_pointer_t gdt_pointer;
    aios_table_pointer_t idt_pointer;
    unsigned i;
    uint16_t tss_selector = TSS_SELECTOR;

    gdt[0] = 0;
    gdt[1] = GDT_KERNEL_CODE;
    gdt[2] = GDT_KERNEL_DATA;
    gdt[3] = GDT_USER_DATA;
    gdt[4] = GDT_USER_CODE;

    tss.rsp0 = (uint64_t)(uintptr_t)aios_boot_stack_top;
    tss.ist1 = (uint64_t)(uintptr_t)(double_fault_stack +
                                     sizeof(double_fault_stack));
    tss.iomap_base = (uint16_t)sizeof(tss);
    install_tss_descriptor();

    gdt_pointer.limit = (uint16_t)(sizeof(gdt) - 1);
    gdt_pointer.base = (uint64_t)(uintptr_t)gdt;
    aios_gdt_load(&gdt_pointer);
    __asm__ volatile ("ltr %0" : : "r"(tss_selector));

    for (i = 0; i < 256; ++i)
        set_idt_gate(i, aios_isr_unexpected, 0);
    for (i = 0; i < 32; ++i)
        set_idt_gate(i, exception_handlers[i], 0);
    /* A dedicated IST stack keeps double-fault reporting independent of the
     * potentially corrupted stack that caused the original failure. */
    set_idt_gate(8, exception_handlers[8], 1);

    idt_pointer.limit = (uint16_t)(sizeof(idt) - 1);
    idt_pointer.base = (uint64_t)(uintptr_t)idt;
    __asm__ volatile ("lidt %0" : : "m"(idt_pointer));
}
