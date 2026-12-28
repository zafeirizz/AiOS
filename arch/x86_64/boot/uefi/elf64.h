#ifndef AIOS_X86_64_ELF64_H
#define AIOS_X86_64_ELF64_H

#include <stddef.h>
#include <stdint.h>

#define AIOS_ELF64_MAX_SEGMENTS 32u
#define AIOS_ELF64_PF_X 1u
#define AIOS_ELF64_PF_W 2u
#define AIOS_ELF64_PF_R 4u

typedef struct {
    uint64_t file_offset;
    uint64_t physical_address;
    uint64_t virtual_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
    uint32_t flags;
} aios_elf64_segment_t;

typedef struct {
    uint64_t entry;
    size_t segment_count;
    aios_elf64_segment_t segments[AIOS_ELF64_MAX_SEGMENTS];
} aios_elf64_image_t;

typedef enum {
    AIOS_ELF64_OK = 0,
    AIOS_ELF64_BAD_ARGUMENT,
    AIOS_ELF64_BAD_HEADER,
    AIOS_ELF64_BAD_PROGRAM_HEADERS,
    AIOS_ELF64_UNSUPPORTED_IMAGE,
    AIOS_ELF64_TOO_MANY_SEGMENTS,
    AIOS_ELF64_BAD_SEGMENT,
    AIOS_ELF64_OVERLAPPING_SEGMENTS,
    AIOS_ELF64_ENTRY_NOT_EXECUTABLE
} aios_elf64_status_t;

/* Parse and validate an ELF64 little-endian x86-64 ET_EXEC kernel image.
 * No memory is allocated and no segment is copied by this routine.
 */
aios_elf64_status_t
aios_elf64_parse(const void *file, size_t file_size, aios_elf64_image_t *image);

#endif
