#ifndef AIOS_X86_64_DESCRIPTOR_TABLES_H
#define AIOS_X86_64_DESCRIPTOR_TABLES_H

#include <stdint.h>

typedef struct {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rdi, rsi, rbp, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip, cs, rflags;
} aios_x86_64_exception_frame_t;

void aios_descriptor_tables_init(void);
void aios_x86_64_exception_dispatch(
    const aios_x86_64_exception_frame_t *frame)
    __attribute__((noreturn));

#endif
