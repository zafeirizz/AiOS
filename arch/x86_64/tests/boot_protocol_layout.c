#include "../include/boot_protocol.h"

_Static_assert(sizeof(aios_memory_region_t) == 32,
               "boot memory-map entry layout changed");
_Static_assert(sizeof(aios_framebuffer_info_t) == 32,
               "framebuffer handoff layout changed");
_Static_assert(sizeof(aios_boot_info_t) == 168,
               "boot-info v1 layout changed");

int main(void) {
    return AIOS_BOOT_INFO_VERSION == 1u ? 0 : 1;
}
