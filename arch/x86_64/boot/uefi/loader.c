#include <efi.h>
#include <efilib.h>
#include <stdint.h>
#include <stddef.h>
#include "elf64.h"
#include "uefi_memory_map.h"
#include "../../include/boot_protocol.h"

#define AIOS_RAW_MAP_BYTES (256u * 1024u)
#define AIOS_MAP_CAPACITY 8192u
#define AIOS_PAGE_SIZE UINT64_C(4096)

#define COM1 0x3F8u

static inline void serial_out(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
static inline uint8_t serial_in(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static void serial_init(void) {
    serial_out(COM1 + 1, 0x00);
    serial_out(COM1 + 3, 0x80);
    serial_out(COM1 + 0, 0x01);
    serial_out(COM1 + 1, 0x00);
    serial_out(COM1 + 3, 0x03);
    serial_out(COM1 + 2, 0xC7);
    serial_out(COM1 + 4, 0x0B);
}
static void serial_text(const char *s) {
    while (*s) {
        unsigned int timeout = 1000000;
        while ((serial_in(COM1 + 5) & 0x20u) == 0u && --timeout != 0u)
            __asm__ volatile ("pause");
        if (timeout != 0u) serial_out(COM1, (uint8_t)*s);
        ++s;
    }
    serial_out(COM1, 13);
    serial_out(COM1, 10);
}

static EFI_GUID loaded_image_guid =
    {0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID simple_fs_guid =
    {0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID file_info_guid =
    {0x09576e92,0x6d3f,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID acpi20_guid =
    {0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0x00,0x80,0xc7,0x3c,0x88,0x81}};

extern void aios_uefi_jump_kernel(uint64_t entry, aios_boot_info_t *info);

static EFI_STATUS fail(EFI_STATUS status, CHAR16 *message) {
    serial_text("UEFI ERROR: loader stopped before kernel handoff");
    Print(L"AiOS UEFI loader: %s (status %r)\r\n", message, status);
    return status;
}

static EFI_STATUS load_kernel(EFI_HANDLE image, void **file_buffer,
                              UINTN *file_size) {
    EFI_STATUS status;
    EFI_LOADED_IMAGE *loaded = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = NULL;
    EFI_FILE_HANDLE root = NULL, file = NULL;
    EFI_FILE_INFO *info = NULL;
    UINTN info_size = 0;

    status = uefi_call_wrapper(BS->HandleProtocol, 3, image,
                               &loaded_image_guid, (void **)&loaded);
    if (EFI_ERROR(status)) return status;
    status = uefi_call_wrapper(BS->HandleProtocol, 3, loaded->DeviceHandle,
                               &simple_fs_guid, (void **)&fs);
    if (EFI_ERROR(status)) return status;
    status = uefi_call_wrapper(fs->OpenVolume, 2, fs, &root);
    if (EFI_ERROR(status)) return status;
    status = uefi_call_wrapper(root->Open, 5, root, &file,
                               L"\\kernel.elf", EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(status)) return status;

    status = uefi_call_wrapper(file->GetInfo, 4, file, &file_info_guid,
                               &info_size, NULL);
    if (status != EFI_BUFFER_TOO_SMALL) return status;
    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               info_size, (void **)&info);
    if (EFI_ERROR(status)) return status;
    status = uefi_call_wrapper(file->GetInfo, 4, file, &file_info_guid,
                               &info_size, info);
    if (EFI_ERROR(status)) return status;
    if (info->FileSize == 0 || info->FileSize > (UINT64_C(64) * 1024 * 1024))
        return EFI_LOAD_ERROR;

    *file_size = (UINTN)info->FileSize;
    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               *file_size, file_buffer);
    if (EFI_ERROR(status)) return status;
    {
        UINTN expected_size = *file_size;
        status = uefi_call_wrapper(file->Read, 3, file, file_size, *file_buffer);
        if (!EFI_ERROR(status) && *file_size != expected_size)
            status = EFI_LOAD_ERROR;
    }
    uefi_call_wrapper(file->Close, 1, file);
    uefi_call_wrapper(root->Close, 1, root);
    uefi_call_wrapper(BS->FreePool, 1, info);
    return status;
}

static EFI_STATUS place_kernel(const void *file, const aios_elf64_image_t *elf,
                               uint64_t *lowest, uint64_t *highest) {
    const uint8_t *bytes = (const uint8_t *)file;
    size_t i;
    *lowest = UINT64_MAX;
    *highest = 0;

    for (i = 0; i < elf->segment_count; ++i) {
        const aios_elf64_segment_t *s = &elf->segments[i];
        uint64_t pages;
        EFI_PHYSICAL_ADDRESS address = s->physical_address;
        EFI_STATUS status;

        if (s->memory_size > UINT64_MAX - (AIOS_PAGE_SIZE - 1))
            return EFI_LOAD_ERROR;
        pages = (s->memory_size + AIOS_PAGE_SIZE - 1) / AIOS_PAGE_SIZE;
        status = uefi_call_wrapper(BS->AllocatePages, 4, AllocateAddress,
                                   EfiLoaderData, (UINTN)pages, &address);
        if (EFI_ERROR(status)) return status;
        CopyMem((void *)(UINTN)s->physical_address,
                (void *)(bytes + (UINTN)s->file_offset), (UINTN)s->file_size);
        if (s->memory_size > s->file_size)
            SetMem((void *)(UINTN)(s->physical_address + s->file_size),
                   (UINTN)(s->memory_size - s->file_size), 0);
        if (s->physical_address < *lowest) *lowest = s->physical_address;
        if (s->physical_address + s->memory_size > *highest)
            *highest = s->physical_address + s->memory_size;
    }
    return EFI_SUCCESS;
}

static uint64_t find_rsdp(EFI_SYSTEM_TABLE *st) {
    UINTN i;
    for (i = 0; i < st->NumberOfTableEntries; ++i) {
        EFI_CONFIGURATION_TABLE *t = &st->ConfigurationTable[i];
        if (CompareGuid(&t->VendorGuid, &acpi20_guid))
            return (uint64_t)(UINTN)t->VendorTable;
    }
    return 0;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *system_table) {
    EFI_STATUS status;
    void *kernel_file = NULL, *raw_map = NULL;
    UINTN kernel_size = 0, map_size = AIOS_RAW_MAP_BYTES;
    UINTN map_key = 0, descriptor_size = 0;
    UINT32 descriptor_version = 0;
    aios_elf64_image_t elf;
    aios_boot_info_t *boot = NULL;
    aios_memory_region_t *regions = NULL;
    uint64_t kernel_low, kernel_high;
    unsigned attempt;

    InitializeLib(image, system_table);
    serial_init();
    serial_text("AiOS UEFI loader: starting");
    Print(L"AiOS UEFI loader: starting\r\n");

    status = load_kernel(image, &kernel_file, &kernel_size);
    if (EFI_ERROR(status)) return fail(status, L"opening kernel.elf");
    serial_text("UEFI: kernel file loaded");

    status = aios_elf64_parse(kernel_file, kernel_size, &elf) == AIOS_ELF64_OK
             ? EFI_SUCCESS : EFI_LOAD_ERROR;
    if (EFI_ERROR(status)) return fail(status, L"validating ELF64 kernel");
    serial_text("UEFI: ELF64 image validated");

    status = place_kernel(kernel_file, &elf, &kernel_low, &kernel_high);
    if (EFI_ERROR(status)) return fail(status, L"placing kernel segments");
    serial_text("UEFI: kernel segments placed");

    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               sizeof(*boot), (void **)&boot);
    if (EFI_ERROR(status)) return fail(status, L"allocating boot information");
    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               AIOS_MAP_CAPACITY * sizeof(*regions),
                               (void **)&regions);
    if (EFI_ERROR(status)) return fail(status, L"allocating memory map output");
    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               AIOS_RAW_MAP_BYTES, &raw_map);
    if (EFI_ERROR(status)) return fail(status, L"allocating firmware map buffer");

    SetMem(boot, sizeof(*boot), 0);
    boot->magic = AIOS_BOOT_INFO_MAGIC;
    boot->version = AIOS_BOOT_INFO_VERSION;
    boot->structure_size = sizeof(*boot);
    boot->kernel_physical_base = kernel_low;
    boot->kernel_virtual_base = kernel_low;
    boot->kernel_image_size = kernel_high - kernel_low;
    boot->rsdp_address = find_rsdp(system_table);

    for (attempt = 0; attempt < 4; ++attempt) {
        size_t region_count = 0;
        map_size = AIOS_RAW_MAP_BYTES;
        status = uefi_call_wrapper(BS->GetMemoryMap, 5, &map_size, raw_map,
                                   &map_key, &descriptor_size,
                                   &descriptor_version);
        if (EFI_ERROR(status)) return fail(status, L"getting firmware memory map");

        if (aios_uefi_memory_map_convert(raw_map, map_size, descriptor_size,
                regions, AIOS_MAP_CAPACITY, &region_count) != AIOS_UEFI_MAP_OK)
            return fail(EFI_LOAD_ERROR, L"converting firmware memory map");

        boot->memory_map_address = (uint64_t)(UINTN)regions;
        boot->memory_map_entries = region_count;
        boot->memory_map_entry_size = sizeof(*regions);

        status = uefi_call_wrapper(BS->ExitBootServices, 2, image, map_key);
        if (!EFI_ERROR(status)) break;
    }
    if (EFI_ERROR(status)) return status;

    serial_text("UEFI: ExitBootServices complete");
    aios_uefi_jump_kernel(elf.entry, boot);
    for (;;) __asm__ __volatile__("cli; hlt");
}
