#include <stddef.h>
#include <stdint.h>
#include "../include/boot_protocol.h"
#include "../include/memory_map.h"
#include "../include/frame_allocator.h"
#include "../include/descriptor_tables.h"
#include "../include/cpu_features.h"

#define COM1 0x3F8u

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x01); /* 115200 baud */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03); /* 8N1 */
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

static void serial_putc(char c) {
    unsigned int timeout = 1000000;
    while ((inb(COM1 + 5) & 0x20u) == 0u && --timeout != 0u) {
        __asm__ volatile ("pause");
    }
    if (timeout != 0u) {
        outb(COM1, (uint8_t)c);
    }
}

static void serial_write(const char *text) {
    while (*text != '\0') {
        if (*text == '\n') serial_putc('\r');
        serial_putc(*text++);
    }
}

static void serial_write_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    int shift;
    int started = 0;
    serial_write("0x");
    for (shift = 60; shift >= 0; shift -= 4) {
        unsigned int digit = (unsigned int)((value >> shift) & 0xFu);
        if (digit != 0u || started || shift == 0) {
            serial_putc(digits[digit]);
            started = 1;
        }
    }
}

static int boot_info_valid(const aios_boot_info_t *info) {
    if (info == NULL) return 0;
    if (info->magic != AIOS_BOOT_INFO_MAGIC) return 0;
    if (info->version != AIOS_BOOT_INFO_VERSION) return 0;
    if (info->structure_size < sizeof(aios_boot_info_t)) return 0;
    if (info->memory_map_entries == 0u ||
        info->memory_map_address == 0u ||
        info->memory_map_entry_size < sizeof(aios_memory_region_t)) return 0;
    if (info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS] == 0u ||
        info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS] > UINTPTR_MAX ||
        info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE] == 0u ||
        info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE] > SIZE_MAX)
        return 0;
    if (UINT64_MAX -
        info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS] <
        info->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE]) return 0;
    if (info->kernel_physical_base == 0u || info->kernel_image_size == 0u ||
        UINT64_MAX - info->kernel_physical_base < info->kernel_image_size)
        return 0;
    if (info->memory_map_entries >
        UINT64_MAX / info->memory_map_entry_size) return 0;
    return 1;
}

/*
 * First x86-64 kernel milestone. This code deliberately uses only direct
 * port I/O and the versioned boot handoff; it does not call UEFI services.
 */
__attribute__((noreturn))
void aios_x86_64_kernel_main(const aios_boot_info_t *boot_info) {
    serial_init();
    serial_write("\nAiOS x86-64 kernel entered.\n");

    aios_descriptor_tables_init();
    serial_write("GDT, TSS and IDT installed.\n");

    {
        aios_cpu_features_t cpu;
        if (!aios_cpu_initialize(&cpu)) {
            serial_write("BOOT ERROR: CPU does not report long-mode support.\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        serial_write("CPU physical address bits: ");
        serial_write_hex(cpu.physical_address_bits);
        serial_write(". NX: ");
        serial_write(cpu.nx_enabled ? "enabled" : "unavailable");
        serial_write(". Supervisor write protection: enabled.\n");
    }

    if (!boot_info_valid(boot_info)) {
        serial_write("BOOT ERROR: invalid or unsupported boot-info structure.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }

    serial_write("Boot protocol: v1 OK.\n");

    {
        aios_memory_map_summary_t memory_summary;
        aios_memory_map_status_t status =
            aios_memory_map_analyze(boot_info, &memory_summary);
        if (status != AIOS_MEMORY_MAP_OK) {
            serial_write("BOOT ERROR: invalid memory map, status ");
            serial_write_hex((uint64_t)status);
            serial_write(".\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        serial_write("Memory regions: ");
        serial_write_hex(memory_summary.region_count);
        serial_write(", usable regions: ");
        serial_write_hex(memory_summary.usable_region_count);
        serial_write(", usable bytes: ");
        serial_write_hex(memory_summary.usable_bytes);
        serial_write(".\n");
    }

    serial_write("Early memory-map analysis complete.\n");

    {
        aios_frame_allocator_t allocator;
        uint64_t first_frame = 0;
        const uint64_t bitmap_address = boot_info->reserved[
            AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS];
        const uint64_t bitmap_size = boot_info->reserved[
            AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE];
        aios_physical_range_t reserved_ranges[] = {
            {0, UINT64_C(0x100000)}, /* legacy low-memory structures */
            {boot_info->kernel_physical_base, boot_info->kernel_image_size},
            {(uint64_t)(uintptr_t)boot_info, sizeof(*boot_info)},
            {boot_info->memory_map_address,
             boot_info->memory_map_entries * boot_info->memory_map_entry_size},
            {bitmap_address, bitmap_size}
        };
        aios_frame_allocator_status_t status =
            aios_frame_allocator_init(
                &allocator, (uint8_t *)(uintptr_t)bitmap_address,
                (size_t)bitmap_size, boot_info,
                reserved_ranges,
                sizeof(reserved_ranges) / sizeof(reserved_ranges[0]));
        if (status != AIOS_FRAME_ALLOCATOR_OK) {
            serial_write("BOOT ERROR: physical frame allocator status ");
            serial_write_hex((uint64_t)status);
            serial_write(".\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        serial_write("Physical frame allocator ready; free 4 KiB pages: ");
        serial_write_hex(allocator.free_frames);
        serial_write(".\n");

        status = aios_frame_allocator_alloc(&allocator, &first_frame);
        if (status != AIOS_FRAME_ALLOCATOR_OK) {
            serial_write("BOOT ERROR: unable to allocate initial physical page.\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        if (first_frame < UINT64_C(0x100000) ||
            (first_frame >= boot_info->kernel_physical_base &&
             first_frame < boot_info->kernel_physical_base +
                           boot_info->kernel_image_size)) {
            serial_write("BOOT ERROR: allocator returned a reserved physical page.\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        serial_write("First allocated physical page: ");
        serial_write_hex(first_frame);
        serial_write(".\n");
    }

    serial_write("Paging mapper is ready for controlled page-table activation.\n");

    for (;;) __asm__ volatile ("cli; hlt");
}

void aios_x86_64_exception_dispatch(
    const aios_x86_64_exception_frame_t *frame) {
    uint64_t fault_address = 0;
    serial_write("\nFATAL: x86-64 exception vector ");
    serial_write_hex(frame->vector);
    serial_write(", error ");
    serial_write_hex(frame->error_code);
    serial_write(", RIP ");
    serial_write_hex(frame->rip);
    serial_write(", CS ");
    serial_write_hex(frame->cs);
    serial_write(".\n");
    if (frame->vector == 14u) {
        __asm__ volatile ("mov %%cr2, %0" : "=r"(fault_address));
        serial_write("Page-fault address: ");
        serial_write_hex(fault_address);
        serial_write(".\n");
    }
    for (;;) __asm__ volatile ("cli; hlt");
}
