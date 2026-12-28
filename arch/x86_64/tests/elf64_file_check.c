#include <stdio.h>
#include <stdlib.h>
#include "elf64.h"

int main(int argc, char **argv) {
    FILE *f;
    long length;
    void *bytes;
    aios_elf64_image_t image;
    size_t i;

    if (argc != 2) {
        fprintf(stderr, "usage: %s kernel.elf\n", argv[0]);
        return 2;
    }
    f = fopen(argv[1], "rb");
    if (!f) {
        perror(argv[1]);
        return 2;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (length = ftell(f)) <= 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        fprintf(stderr, "could not determine ELF file size\n");
        return 2;
    }
    bytes = malloc((size_t)length);
    if (!bytes) {
        fclose(f);
        return 2;
    }
    if (fread(bytes, 1, (size_t)length, f) != (size_t)length) {
        fclose(f);
        free(bytes);
        fprintf(stderr, "short read of ELF file\n");
        return 2;
    }
    fclose(f);

    if (aios_elf64_parse(bytes, (size_t)length, &image) != AIOS_ELF64_OK) {
        free(bytes);
        fprintf(stderr, "kernel ELF does not satisfy the UEFI loader contract\n");
        return 1;
    }
    printf("ELF64 loader contract OK: entry=0x%llx, load segments=%zu\n",
           (unsigned long long)image.entry, image.segment_count);
    for (i = 0; i < image.segment_count; ++i) {
        printf("  segment %zu: paddr=0x%llx memsz=0x%llx flags=0x%x\n",
               i, (unsigned long long)image.segments[i].physical_address,
               (unsigned long long)image.segments[i].memory_size,
               image.segments[i].flags);
    }
    free(bytes);
    return 0;
}
