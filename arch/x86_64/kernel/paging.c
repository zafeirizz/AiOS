#include <stddef.h>
#include <stdint.h>
#include "../include/paging.h"

#define ENTRY_COUNT 512u
#define PAGE_SIZE AIOS_X86_64_PAGE_SIZE
#define ENTRY_PRESENT AIOS_X86_64_PAGE_PRESENT
#define ENTRY_WRITABLE AIOS_X86_64_PAGE_WRITABLE
#define ENTRY_USER AIOS_X86_64_PAGE_USER
#define ENTRY_LARGE UINT64_C(0x080)
#define ENTRY_ALLOWED_FLAGS (AIOS_X86_64_PAGE_WRITABLE | \
    AIOS_X86_64_PAGE_USER | AIOS_X86_64_PAGE_WRITE_THROUGH | \
    AIOS_X86_64_PAGE_CACHE_DISABLE | AIOS_X86_64_PAGE_GLOBAL | \
    AIOS_X86_64_PAGE_NO_EXECUTE)

int aios_x86_64_is_canonical(uint64_t address) {
    uint64_t upper = address >> 48;
    return ((address & (UINT64_C(1) << 47)) == 0)
        ? upper == 0
        : upper == UINT64_C(0xFFFF);
}

static uint16_t index_for(uint64_t address, unsigned shift) {
    return (uint16_t)((address >> shift) & UINT64_C(0x1FF));
}

static int canonical_range(uint64_t start, uint64_t size) {
    uint64_t last;
    if (size == 0 || UINT64_MAX - start < size - 1) return 0;
    last = start + size - 1;
    return aios_x86_64_is_canonical(start) &&
           aios_x86_64_is_canonical(last);
}

static volatile uint64_t *resolve_table(
    const aios_paging_operations_t *ops, uint64_t physical) {
    if ((physical & (PAGE_SIZE - 1)) != 0 ||
        (physical & ~AIOS_X86_64_PAGE_ADDRESS_MASK) != 0)
        return NULL;
    return ops->resolve_page(ops->context, physical);
}

static aios_paging_status_t next_table(
    const aios_paging_operations_t *ops, volatile uint64_t *parent,
    uint16_t index, int user_mapping, volatile uint64_t **child) {
    uint64_t entry = parent[index];
    uint64_t physical;

    if ((entry & ENTRY_PRESENT) != 0) {
        if ((entry & ENTRY_LARGE) != 0) return AIOS_PAGING_BAD_TABLE;
        /* Leaf permissions enforce RO/supervisor access; parent levels must
         * permit writes, and must permit user access for user leaf mappings. */
        entry |= ENTRY_WRITABLE;
        if (user_mapping) entry |= ENTRY_USER;
        parent[index] = entry;
        physical = entry & AIOS_X86_64_PAGE_ADDRESS_MASK;
    } else {
        if (!ops->allocate_page(ops->context, &physical))
            return AIOS_PAGING_OUT_OF_MEMORY;
        if ((physical & (PAGE_SIZE - 1)) != 0 ||
            (physical & ~AIOS_X86_64_PAGE_ADDRESS_MASK) != 0)
            return AIOS_PAGING_BAD_TABLE;
        *child = resolve_table(ops, physical);
        if (*child == NULL) return AIOS_PAGING_BAD_TABLE;
        for (size_t i = 0; i < ENTRY_COUNT; ++i) (*child)[i] = 0;
        parent[index] = physical | ENTRY_PRESENT | ENTRY_WRITABLE |
                        (user_mapping ? ENTRY_USER : 0);
        return AIOS_PAGING_OK;
    }

    *child = resolve_table(ops, physical);
    return *child == NULL ? AIOS_PAGING_BAD_TABLE : AIOS_PAGING_OK;
}

aios_paging_status_t aios_x86_64_map_page(
    const aios_paging_operations_t *ops, uint64_t root_physical,
    uint64_t virtual_address, uint64_t physical_address, uint64_t flags) {
    volatile uint64_t *pml4, *pdpt, *pd, *pt;
    aios_paging_status_t status;
    int user_mapping = (flags & ENTRY_USER) != 0;

    if (ops == NULL || ops->allocate_page == NULL ||
        ops->resolve_page == NULL)
        return AIOS_PAGING_BAD_ARGUMENT;
    if (!canonical_range(virtual_address, PAGE_SIZE))
        return AIOS_PAGING_NON_CANONICAL_ADDRESS;
    if ((root_physical & (PAGE_SIZE - 1)) != 0 ||
        (virtual_address & (PAGE_SIZE - 1)) != 0 ||
        (physical_address & (PAGE_SIZE - 1)) != 0 ||
        (physical_address & ~AIOS_X86_64_PAGE_ADDRESS_MASK) != 0)
        return AIOS_PAGING_UNALIGNED_ADDRESS;
    if ((flags & ~ENTRY_ALLOWED_FLAGS) != 0)
        return AIOS_PAGING_INVALID_FLAGS;

    pml4 = resolve_table(ops, root_physical);
    if (pml4 == NULL) return AIOS_PAGING_BAD_TABLE;

    status = next_table(ops, pml4, index_for(virtual_address, 39),
                        user_mapping, &pdpt);
    if (status != AIOS_PAGING_OK) return status;
    status = next_table(ops, pdpt, index_for(virtual_address, 30),
                        user_mapping, &pd);
    if (status != AIOS_PAGING_OK) return status;
    status = next_table(ops, pd, index_for(virtual_address, 21),
                        user_mapping, &pt);
    if (status != AIOS_PAGING_OK) return status;

    {
        uint16_t index = index_for(virtual_address, 12);
        if ((pt[index] & ENTRY_PRESENT) != 0)
            return AIOS_PAGING_ALREADY_MAPPED;
        pt[index] = physical_address | ENTRY_PRESENT | flags;
    }
    return AIOS_PAGING_OK;
}

aios_paging_status_t aios_x86_64_map_large_page(
    const aios_paging_operations_t *ops, uint64_t root_physical,
    uint64_t virtual_address, uint64_t physical_address, uint64_t flags) {
    const uint64_t large_page_size = UINT64_C(0x200000);
    const uint64_t large_address_mask = UINT64_C(0x000FFFFFFFE00000);
    volatile uint64_t *pml4, *pdpt, *pd;
    aios_paging_status_t status;
    int user_mapping = (flags & ENTRY_USER) != 0;

    if (ops == NULL || ops->allocate_page == NULL ||
        ops->resolve_page == NULL)
        return AIOS_PAGING_BAD_ARGUMENT;
    if (!canonical_range(virtual_address, large_page_size))
        return AIOS_PAGING_NON_CANONICAL_ADDRESS;
    if ((root_physical & (PAGE_SIZE - 1)) != 0 ||
        (virtual_address & (large_page_size - 1)) != 0 ||
        (physical_address & (large_page_size - 1)) != 0 ||
        (physical_address & ~large_address_mask) != 0)
        return AIOS_PAGING_UNALIGNED_ADDRESS;
    if ((flags & ~ENTRY_ALLOWED_FLAGS) != 0)
        return AIOS_PAGING_INVALID_FLAGS;

    pml4 = resolve_table(ops, root_physical);
    if (pml4 == NULL) return AIOS_PAGING_BAD_TABLE;

    status = next_table(ops, pml4, index_for(virtual_address, 39),
                        user_mapping, &pdpt);
    if (status != AIOS_PAGING_OK) return status;
    status = next_table(ops, pdpt, index_for(virtual_address, 30),
                        user_mapping, &pd);
    if (status != AIOS_PAGING_OK) return status;

    {
        uint16_t index = index_for(virtual_address, 21);
        if ((pd[index] & ENTRY_PRESENT) != 0)
            return AIOS_PAGING_ALREADY_MAPPED;
        pd[index] = physical_address | ENTRY_PRESENT | AIOS_X86_64_PAGE_LARGE | flags;
    }
    return AIOS_PAGING_OK;
}
