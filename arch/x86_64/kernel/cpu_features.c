#include <stdint.h>
#include "../include/cpu_features.h"

#define CPUID_EXT_MAX       UINT32_C(0x80000000)
#define CPUID_EXT_FEATURES  UINT32_C(0x80000001)
#define CPUID_PHYS_BITS     UINT32_C(0x80000008)
#define CPUID_BASIC_FEATURE UINT32_C(1)
#define CPUID_STRUCTURED    UINT32_C(7)
#define EFER_MSR            UINT32_C(0xC0000080)
#define EFER_NXE            (UINT64_C(1) << 11)
#define CR0_WRITE_PROTECT   (UINT64_C(1) << 16)

static void cpuid(uint32_t leaf, uint32_t subleaf,
                  uint32_t *a, uint32_t *b,
                  uint32_t *c, uint32_t *d) {
    uint32_t eax = leaf, ebx, ecx = subleaf, edx;
    __asm__ volatile ("cpuid"
        : "+a"(eax), "=b"(ebx), "+c"(ecx), "=d"(edx));
    *a = eax;
    *b = ebx;
    *c = ecx;
    *d = edx;
}

static uint64_t read_msr(uint32_t msr) {
    uint32_t low, high;
    __asm__ volatile ("rdmsr"
        : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | low;
}

static void write_msr(uint32_t msr, uint64_t value) {
    uint32_t low = (uint32_t)value;
    uint32_t high = (uint32_t)(value >> 32);
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(low), "d"(high));
}

int aios_cpu_initialize(aios_cpu_features_t *features) {
    uint32_t a, b, c, d, max_basic, max_extended;
    uint64_t cr0;

    if (features == 0) return 0;
    features->physical_address_bits = 36;
    features->long_mode = 0;
    features->nx_supported = 0;
    features->nx_enabled = 0;
    features->syscall_supported = 0;
    features->apic_supported = 0;
    features->smep_supported = 0;
    features->smap_supported = 0;

    cpuid(0, 0, &max_basic, &b, &c, &d);
    cpuid(CPUID_EXT_MAX, 0, &max_extended, &b, &c, &d);

    if (max_basic >= CPUID_BASIC_FEATURE) {
        cpuid(CPUID_BASIC_FEATURE, 0, &a, &b, &c, &d);
        features->apic_supported = (uint8_t)((d >> 9) & 1u);
    }

    if (max_basic >= CPUID_STRUCTURED) {
        cpuid(CPUID_STRUCTURED, 0, &a, &b, &c, &d);
        features->smep_supported = (uint8_t)((b >> 7) & 1u);
        features->smap_supported = (uint8_t)((b >> 20) & 1u);
    }

    if (max_extended >= CPUID_EXT_FEATURES) {
        cpuid(CPUID_EXT_FEATURES, 0, &a, &b, &c, &d);
        features->syscall_supported = (uint8_t)((d >> 11) & 1u);
        features->nx_supported = (uint8_t)((d >> 20) & 1u);
        features->long_mode = (uint8_t)((d >> 29) & 1u);
    }

    if (max_extended >= CPUID_PHYS_BITS) {
        cpuid(CPUID_PHYS_BITS, 0, &a, &b, &c, &d);
        if ((a & 0xFFu) != 0u && (a & 0xFFu) <= 52u)
            features->physical_address_bits = (uint8_t)(a & 0xFFu);
    }

    if (!features->long_mode) return 0;

    cr0 = 0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= CR0_WRITE_PROTECT;
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0) : "memory");

    if (features->nx_supported) {
        uint64_t efer = read_msr(EFER_MSR);
        efer |= EFER_NXE;
        write_msr(EFER_MSR, efer);
        features->nx_enabled = 1;
    }

    return 1;
}
