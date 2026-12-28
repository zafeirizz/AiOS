#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../include/paging.h"

#define TEST_PAGES 8
static uint64_t pages[TEST_PAGES][512];
static uint64_t next_page = 0x2000;

static int allocate_page(void *context, uint64_t *physical) {
    (void)context;
    if (next_page >= 0x1000 + TEST_PAGES * 0x1000) return 0;
    *physical = next_page;
    next_page += 0x1000;
    return 1;
}

static volatile uint64_t *resolve_page(void *context, uint64_t physical) {
    size_t index;
    (void)context;
    if (physical < 0x1000 || (physical & 0xFFF) != 0) return NULL;
    index = (size_t)((physical - 0x1000) / 0x1000);
    if (index >= TEST_PAGES) return NULL;
    return pages[index];
}

int main(void) {
    aios_paging_operations_t ops = {NULL, allocate_page, resolve_page};
    uint64_t flags = AIOS_X86_64_PAGE_WRITABLE;
    volatile uint64_t *pml4 = pages[0];

    assert(aios_x86_64_is_canonical(0));
    assert(aios_x86_64_is_canonical(UINT64_C(0x00007FFFFFFFFFFF)));
    assert(aios_x86_64_is_canonical(UINT64_C(0xFFFF800000000000)));
    assert(!aios_x86_64_is_canonical(UINT64_C(0x0000800000000000)));
    assert(!aios_x86_64_is_canonical(UINT64_C(0xFFFF7FFFFFFFFFFF)));

    assert(aios_x86_64_map_page(&ops, 0x1000, 0x400000,
        0x9000, flags) == AIOS_PAGING_OK);
    assert(aios_x86_64_map_page(&ops, 0x1000, 0x400000,
        0xA000, flags) == AIOS_PAGING_ALREADY_MAPPED);
    assert(aios_x86_64_map_page(&ops, 0x1000,
        UINT64_C(0x0000800000000000), 0xB000, flags) ==
        AIOS_PAGING_NON_CANONICAL_ADDRESS);
    assert(aios_x86_64_map_page(&ops, 0x1000,
        UINT64_C(0x00007FFFFFFFF000), 0xB000, flags) ==
        AIOS_PAGING_NON_CANONICAL_ADDRESS);
    assert(aios_x86_64_map_page(&ops, 0x1000, 0x400001,
        0xB000, flags) == AIOS_PAGING_UNALIGNED_ADDRESS);
    assert(aios_x86_64_map_page(&ops, 0x1000, 0x800000,
        0xC000, UINT64_C(0x200)) == AIOS_PAGING_INVALID_FLAGS);

    /* Inspect the installed leaf and all intermediate permissions. */
    {
        volatile uint64_t *pdpt = pages[1];
        volatile uint64_t *pd = pages[2];
        volatile uint64_t *pt = pages[3];
        assert((pml4[0] & AIOS_X86_64_PAGE_ADDRESS_MASK) == 0x2000);
        assert((pdpt[0] & AIOS_X86_64_PAGE_ADDRESS_MASK) == 0x3000);
        assert((pd[2] & AIOS_X86_64_PAGE_ADDRESS_MASK) == 0x4000);
        assert(pt[0] == (0x9000 | AIOS_X86_64_PAGE_PRESENT |
                         AIOS_X86_64_PAGE_WRITABLE));
    }

    /* Large-page mappings use a PDE with PS set and reject overlap. */
    assert(aios_x86_64_map_large_page(&ops, 0x1000, 0x200000,
        0x200000, AIOS_X86_64_PAGE_WRITABLE) == AIOS_PAGING_OK);
    assert((pages[2][1] & (AIOS_X86_64_PAGE_ADDRESS_MASK |
        AIOS_X86_64_PAGE_PRESENT | AIOS_X86_64_PAGE_WRITABLE |
        AIOS_X86_64_PAGE_LARGE)) ==
        (0x200000 | AIOS_X86_64_PAGE_PRESENT |
         AIOS_X86_64_PAGE_WRITABLE | AIOS_X86_64_PAGE_LARGE));
    assert(aios_x86_64_map_page(&ops, 0x1000, 0x200000,
        0x200000, flags) == AIOS_PAGING_BAD_TABLE);
    assert(aios_x86_64_map_large_page(&ops, 0x1000, 0x201000,
        0x200000, flags) == AIOS_PAGING_UNALIGNED_ADDRESS);

    /* A user mapping must mark every intermediate level user-accessible. */
    assert(aios_x86_64_map_page(&ops, 0x1000, 0x500000,
        0xD000, AIOS_X86_64_PAGE_USER) == AIOS_PAGING_OK);
    assert((pml4[0] & AIOS_X86_64_PAGE_USER) != 0);
    assert((pages[1][0] & AIOS_X86_64_PAGE_USER) != 0);
    assert((pages[2][2] & AIOS_X86_64_PAGE_USER) != 0);
    assert((pages[3][256] & (AIOS_X86_64_PAGE_ADDRESS_MASK |
        AIOS_X86_64_PAGE_PRESENT | AIOS_X86_64_PAGE_USER)) ==
        (0xD000 | AIOS_X86_64_PAGE_PRESENT | AIOS_X86_64_PAGE_USER));

    puts("AiOS x86-64 paging tests passed.");
    return 0;
}
