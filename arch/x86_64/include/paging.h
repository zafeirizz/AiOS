#ifndef AIOS_X86_64_PAGING_H
#define AIOS_X86_64_PAGING_H

#include <stdint.h>

#define AIOS_X86_64_PAGE_SIZE UINT64_C(4096)
#define AIOS_X86_64_PAGE_PRESENT UINT64_C(0x001)
#define AIOS_X86_64_PAGE_LARGE UINT64_C(0x080)
#define AIOS_X86_64_PAGE_WRITABLE UINT64_C(0x002)
#define AIOS_X86_64_PAGE_USER UINT64_C(0x004)
#define AIOS_X86_64_PAGE_WRITE_THROUGH UINT64_C(0x008)
#define AIOS_X86_64_PAGE_CACHE_DISABLE UINT64_C(0x010)
#define AIOS_X86_64_PAGE_GLOBAL UINT64_C(0x100)
#define AIOS_X86_64_PAGE_NO_EXECUTE (UINT64_C(1) << 63)
#define AIOS_X86_64_PAGE_ADDRESS_MASK UINT64_C(0x000FFFFFFFFFF000)

typedef enum {
    AIOS_PAGING_OK = 0,
    AIOS_PAGING_BAD_ARGUMENT,
    AIOS_PAGING_NON_CANONICAL_ADDRESS,
    AIOS_PAGING_UNALIGNED_ADDRESS,
    AIOS_PAGING_INVALID_FLAGS,
    AIOS_PAGING_OUT_OF_MEMORY,
    AIOS_PAGING_BAD_TABLE,
    AIOS_PAGING_ALREADY_MAPPED
} aios_paging_status_t;

/* The allocator returns a zeroed-or-uninitialized physical 4 KiB page.
 * The resolver returns its kernel-accessible virtual mapping. */
typedef int (*aios_paging_allocate_page_fn)(void *context,
                                             uint64_t *physical_address);
typedef volatile uint64_t *(*aios_paging_resolve_page_fn)(
    void *context, uint64_t physical_address);

typedef struct {
    void *context;
    aios_paging_allocate_page_fn allocate_page;
    aios_paging_resolve_page_fn resolve_page;
} aios_paging_operations_t;

/*
 * Add a 4 KiB mapping to a four-level x86-64 page-table hierarchy.
 * 'root_physical' is the PML4 physical address. Flags are leaf permissions
 * (RW, USER, PWT, PCD, GLOBAL, NX); PRESENT is added by this routine.
 * NX requires EFER.NXE to have been enabled by platform initialization.
 * Existing mappings are never overwritten.
 */
aios_paging_status_t aios_x86_64_map_page(
    const aios_paging_operations_t *operations,
    uint64_t root_physical,
    uint64_t virtual_address,
    uint64_t physical_address,
    uint64_t flags);

/* Map an aligned 2 MiB page using a PDE with the PS bit set. */
aios_paging_status_t aios_x86_64_map_large_page(
    const aios_paging_operations_t *operations,
    uint64_t root_physical,
    uint64_t virtual_address,
    uint64_t physical_address,
    uint64_t flags);

int aios_x86_64_is_canonical(uint64_t virtual_address);

#endif
