#include "elf64.h"

#define ELF_HEADER_SIZE 64u
#define ELF_PROGRAM_HEADER_SIZE 56u
#define ELFCLASS64 2u
#define ELFDATA2LSB 1u
#define EV_CURRENT 1u
#define ET_EXEC 2u
#define EM_X86_64 62u
#define PT_LOAD 1u

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8);
}
static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t u64(const uint8_t *p) {
    return (uint64_t)u32(p) | ((uint64_t)u32(p + 4) << 32);
}
static int add_ok(uint64_t a, uint64_t b, uint64_t *out) {
    if (UINT64_MAX - a < b) return 0;
    *out = a + b;
    return 1;
}
static int range_in_file(uint64_t offset, uint64_t length, size_t file_size) {
    uint64_t end;
    return add_ok(offset, length, &end) && end <= (uint64_t)file_size;
}

aios_elf64_status_t
aios_elf64_parse(const void *file, size_t file_size, aios_elf64_image_t *image) {
    const uint8_t *b = (const uint8_t *)file;
    uint64_t phoff, entry;
    uint16_t phentsize, phnum, i;
    size_t loads = 0;
    int entry_executable = 0;

    if (!file || !image) return AIOS_ELF64_BAD_ARGUMENT;
    image->entry = 0;
    image->segment_count = 0;
    if (file_size < ELF_HEADER_SIZE) return AIOS_ELF64_BAD_HEADER;

    if (b[0] != 0x7f || b[1] != 'E' || b[2] != 'L' || b[3] != 'F' ||
        b[4] != ELFCLASS64 || b[5] != ELFDATA2LSB || b[6] != EV_CURRENT ||
        u16(b + 16) != ET_EXEC || u16(b + 18) != EM_X86_64 ||
        u32(b + 20) != EV_CURRENT || u16(b + 52) < ELF_HEADER_SIZE)
        return AIOS_ELF64_UNSUPPORTED_IMAGE;

    entry = u64(b + 24);
    phoff = u64(b + 32);
    phentsize = u16(b + 54);
    phnum = u16(b + 56);
    if (phentsize < ELF_PROGRAM_HEADER_SIZE || phnum == 0 ||
        !range_in_file(phoff, (uint64_t)phentsize * phnum, file_size))
        return AIOS_ELF64_BAD_PROGRAM_HEADERS;

    for (i = 0; i < phnum; ++i) {
        const uint8_t *p = b + (size_t)phoff + (size_t)i * phentsize;
        uint32_t type = u32(p);
        uint32_t flags = u32(p + 4);
        uint64_t offset, vaddr, paddr, filesz, memsz, align, pend, vend;
        size_t j;

        if (type != PT_LOAD) continue;
        if (loads >= AIOS_ELF64_MAX_SEGMENTS) return AIOS_ELF64_TOO_MANY_SEGMENTS;
        offset = u64(p + 8);
        vaddr = u64(p + 16);
        paddr = u64(p + 24);
        filesz = u64(p + 32);
        memsz = u64(p + 40);
        align = u64(p + 48);

        if (memsz == 0 || filesz > memsz || paddr != vaddr ||\n            (paddr & UINT64_C(0xFFF)) != 0 ||
            !range_in_file(offset, filesz, file_size) ||
            !add_ok(paddr, memsz, &pend) ||
            !add_ok(vaddr, memsz, &vend) ||\n            pend > UINT64_MAX - UINT64_C(0xFFF) ||
            (align > 1 && ((align & (align - 1)) != 0 ||
                           (vaddr % align) != (offset % align))))
            return AIOS_ELF64_BAD_SEGMENT;

        for (j = 0; j < loads; ++j) {
            uint64_t old_base = image->segments[j].physical_address;
            uint64_t old_end = old_base + image->segments[j].memory_size;
            uint64_t rounded_end = (pend + UINT64_C(0xFFF)) & ~UINT64_C(0xFFF);
            uint64_t old_rounded_end = (old_end + UINT64_C(0xFFF)) & ~UINT64_C(0xFFF);
            if (paddr < old_rounded_end && old_base < rounded_end)
                return AIOS_ELF64_OVERLAPPING_SEGMENTS;
        }

        image->segments[loads].file_offset = offset;
        image->segments[loads].physical_address = paddr;
        image->segments[loads].virtual_address = vaddr;
        image->segments[loads].file_size = filesz;
        image->segments[loads].memory_size = memsz;
        image->segments[loads].alignment = align;
        image->segments[loads].flags = flags;
        if ((flags & AIOS_ELF64_PF_X) && entry >= vaddr && entry < vend)
            entry_executable = 1;
        ++loads;
    }

    if (loads == 0) return AIOS_ELF64_BAD_PROGRAM_HEADERS;
    if (!entry_executable) return AIOS_ELF64_ENTRY_NOT_EXECUTABLE;
    image->entry = entry;
    image->segment_count = loads;
    return AIOS_ELF64_OK;
}
