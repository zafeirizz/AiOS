#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../boot/uefi/elf64.h"

static void p16(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void p32(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static void p64(uint8_t *p,uint64_t v){p32(p,(uint32_t)v);p32(p+4,(uint32_t)(v>>32));}
static void make_header(uint8_t *b) {
    memset(b,0,8192); b[0]=0x7f;b[1]='E';b[2]='L';b[3]='F';b[4]=2;b[5]=1;b[6]=1;
    p16(b+16,2);p16(b+18,62);p32(b+20,1);p64(b+24,0x100000);
    p64(b+32,64);p16(b+52,64);p16(b+54,56);p16(b+56,1);
    p32(b+64,1);p32(b+68,5);p64(b+72,0x1000);p64(b+80,0x100000);
    p64(b+88,0x100000);p64(b+96,16);p64(b+104,32);p64(b+112,0x1000);
}
int main(void) {
    uint8_t b[8192]; aios_elf64_image_t image;
    make_header(b);
    assert(aios_elf64_parse(b,sizeof(b),&image)==AIOS_ELF64_OK);
    assert(image.entry==0x100000 && image.segment_count==1);
    assert(image.segments[0].file_offset==0x1000 && image.segments[0].memory_size==32);
    assert(aios_elf64_parse(b,80,&image)==AIOS_ELF64_BAD_PROGRAM_HEADERS);
    make_header(b); p64(b+104,8);
    assert(aios_elf64_parse(b,sizeof(b),&image)==AIOS_ELF64_BAD_SEGMENT);
    make_header(b); p64(b+88,UINT64_MAX-8); p64(b+104,32);
    assert(aios_elf64_parse(b,sizeof(b),&image)==AIOS_ELF64_BAD_SEGMENT);
    make_header(b); p64(b+24,0x200000);
    assert(aios_elf64_parse(b,sizeof(b),&image)==AIOS_ELF64_ENTRY_NOT_EXECUTABLE);
    puts("x86-64 ELF64 loader parser tests passed");
    return 0;
}
