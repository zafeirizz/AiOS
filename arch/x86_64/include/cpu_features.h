#ifndef AIOS_X86_64_CPU_FEATURES_H
#define AIOS_X86_64_CPU_FEATURES_H

#include <stdint.h>

typedef struct {
    uint8_t physical_address_bits;
    uint8_t long_mode;
    uint8_t nx_supported;
    uint8_t nx_enabled;
    uint8_t syscall_supported;
    uint8_t apic_supported;
    uint8_t smep_supported;
    uint8_t smap_supported;
} aios_cpu_features_t;

/* Detect architectural features and enable safe kernel write protection.
 * NXE is enabled only when CPUID advertises NX support. */
int aios_cpu_initialize(aios_cpu_features_t *features);

#endif
