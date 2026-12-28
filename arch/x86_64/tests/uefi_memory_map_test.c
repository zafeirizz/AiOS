#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../boot/uefi/uefi_memory_map.h"

static void put32(uint8_t *p, uint32_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); p[2]=(uint8_t)(v>>16); p[3]=(uint8_t)(v>>24);
}
static void put64(uint8_t *p, uint64_t v) {
    put32(p,(uint32_t)v); put32(p+4,(uint32_t)(v>>32));
}
static void descriptor(uint8_t *p, uint32_t type, uint64_t base,
                       uint64_t pages, uint64_t attributes) {
    memset(p,0,48);
    put32(p,type); put64(p+8,base); put64(p+24,pages); put64(p+32,attributes);
}

int main(void) {
    uint8_t map[2 * 48];
    aios_memory_region_t out[2];
    size_t count = 0;

    descriptor(map,7,0x100000,0x100,UINT64_C(0x100000008));
    descriptor(map+48,4,0x300000,0x20,UINT64_C(0x20000));
    assert(aios_uefi_memory_map_convert(map,sizeof(map),48,out,2,&count)==AIOS_UEFI_MAP_OK);
    assert(count==2);
    assert(out[0].base==0x100000 && out[0].length==0x100000);
    assert(out[0].type==AIOS_MEMORY_USABLE && out[0].attributes==UINT64_C(0x100000008));
    assert(out[1].type==AIOS_MEMORY_LOADER_RECLAIM);

    assert(aios_uefi_memory_map_convert(map,sizeof(map),48,out,1,&count)==AIOS_UEFI_MAP_OUTPUT_TOO_SMALL);
    assert(aios_uefi_memory_map_convert(map,sizeof(map),39,out,2,&count)==AIOS_UEFI_MAP_BAD_LAYOUT);
    assert(aios_uefi_memory_map_convert(map,95,48,out,2,&count)==AIOS_UEFI_MAP_BAD_LAYOUT);

    descriptor(map,7,UINT64_MAX-0xFFF,2,0);
    assert(aios_uefi_memory_map_convert(map,48,48,out,2,&count)==AIOS_UEFI_MAP_RANGE_OVERFLOW);
    descriptor(map,7,0x1000,0,0);
    assert(aios_uefi_memory_map_convert(map,48,48,out,2,&count)==AIOS_UEFI_MAP_RANGE_OVERFLOW);

    puts("x86-64 UEFI memory map conversion tests passed");
    return 0;
}
