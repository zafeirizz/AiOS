#include <stddef.h>
#include <stdint.h>
#include "../include/boot_protocol.h"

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

static int boot_info_valid(const aios_boot_info_t *info) {
    if (info == NULL) return 0;
    if (info->magic != AIOS_BOOT_INFO_MAGIC) return 0;
    if (info->version != AIOS_BOOT_INFO_VERSION) return 0;
    if (info->structure_size < sizeof(aios_boot_info_t)) return 0;
    if (info->memory_map_entries != 0u &&
        (info->memory_map_address == 0u ||
         info->memory_map_entry_size < sizeof(aios_memory_region_t))) return 0;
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

    if (!boot_info_valid(boot_info)) {
        serial_write("BOOT ERROR: invalid or unsupported boot-info structure.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }

    serial_write("Boot protocol: v1 OK.\n");
    serial_write("Early kernel initialization complete.\n");
    serial_write("HAL, physical memory manager and scheduler are next.\n");

    for (;;) __asm__ volatile ("cli; hlt");
}
