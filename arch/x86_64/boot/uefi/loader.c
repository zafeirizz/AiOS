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
#define AIOS_MAX_FRAME_BITMAP_BYTES (64u * 1024u * 1024u)

static EFI_GUID loaded_image_guid =
    {0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID simple_fs_guid =
    {0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID file_info_guid =
    {0x09576e92,0x6d3f,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static EFI_GUID acpi20_guid =
    {0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0x00,0x80,0xc7,0x3c,0x88,0x81}};

extern void aios_uefi_jump_kernel(uint64_t entry, aios_boot_info_t *info);

static void memory_copy(void *destination, const void *source, size_t length) {
    uint8_t *out = (uint8_t *)destination;
    const uint8_t *in = (const uint8_t *)source;
    size_t i;
    for (i = 0; i < length; ++i) out[i] = in[i];
}

static void memory_zero(void *destination, size_t length) {
    uint8_t *out = (uint8_t *)destination;
    size_t i;
    for (i = 0; i < length; ++i) out[i] = 0;
}

static int guid_equal(const EFI_GUID *a, const EFI_GUID *b) {
    const uint8_t *left = (const uint8_t *)a;
    const uint8_t *right = (const uint8_t *)b;
    size_t i;
    for (i = 0; i < sizeof(EFI_GUID); ++i)
        if (left[i] != right[i]) return 0;
    return 1;
}

static void debug_write(const char *message) {
    const uint16_t port = 0x402u;
    while (*message != '\0') {
        uint8_t value = (uint8_t)*message++;
        __asm__ volatile ("outb %0, %1" : : "a"(value), "d"(port));
    }
}

static void debug_status(EFI_STATUS status) {
    static const char digits[] = "0123456789ABCDEF";
    int shift;
    for (shift = 60; shift >= 0; shift -= 4) {
        uint8_t value = (uint8_t)digits[(status >> shift) & 0xFu];
        __asm__ volatile ("outb %0, %1" : : "a"(value), "d"((uint16_t)0x402u));
    }
}

static EFI_STATUS fail(EFI_STATUS status, CHAR16 *message) {
    (void)message;
    debug_write("UEFI: failure status=0x");
    debug_status(status);
    debug_write("\n");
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
        memory_copy((void *)(UINTN)s->physical_address,
                (void *)(bytes + (UINTN)s->file_offset), (UINTN)s->file_size);
        if (s->memory_size > s->file_size)
            memory_zero((void *)(UINTN)(s->physical_address + s->file_size),
                   (size_t)(s->memory_size - s->file_size));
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
        if (guid_equal(&t->VendorGuid, &acpi20_guid))
            return (uint64_t)(UINTN)t->VendorTable;
    }
    return 0;
}

/* Allocate the frame bitmap before the final GetMemoryMap/ExitBootServices
 * sequence. The final map is fetched again because AllocatePool changes it. */
static EFI_STATUS allocate_frame_bitmap(
    void *raw_map, aios_memory_region_t *regions,
    void **bitmap, UINTN *bitmap_size) {
    EFI_STATUS status;
    UINTN map_size = AIOS_RAW_MAP_BYTES;
    UINTN map_key = 0, descriptor_size = 0;
    UINT32 descriptor_version = 0;
    size_t region_count = 0, i;
    uint64_t max_usable_end = 0, frame_count, bytes;

    status = uefi_call_wrapper(BS->GetMemoryMap, 5, &map_size, raw_map,
                               &map_key, &descriptor_size,
                               &descriptor_version);
    if (EFI_ERROR(status)) return status;

    if (aios_uefi_memory_map_convert(raw_map, map_size, descriptor_size,
            regions, AIOS_MAP_CAPACITY, &region_count) != AIOS_UEFI_MAP_OK)
        return EFI_LOAD_ERROR;

    for (i = 0; i < region_count; ++i) {
        uint64_t end;
        if (regions[i].type != AIOS_MEMORY_USABLE) continue;
        if (UINT64_MAX - regions[i].base < regions[i].length)
            return EFI_LOAD_ERROR;
        end = regions[i].base + regions[i].length;
        if (end > max_usable_end) max_usable_end = end;
    }

    if (max_usable_end == 0 ||
        max_usable_end > UINT64_MAX - (AIOS_PAGE_SIZE - 1))
        return EFI_OUT_OF_RESOURCES;
    frame_count = (max_usable_end + AIOS_PAGE_SIZE - 1) / AIOS_PAGE_SIZE;
    if (frame_count > UINT64_MAX - 7) return EFI_OUT_OF_RESOURCES;
    bytes = (frame_count + 7) / 8;
    if (bytes == 0 || bytes > AIOS_MAX_FRAME_BITMAP_BYTES ||
        bytes > (uint64_t)(UINTN)-1)
        return EFI_OUT_OF_RESOURCES;

    *bitmap_size = (UINTN)bytes;
    status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                               *bitmap_size, bitmap);
    return status;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *system_table) {
    EFI_STATUS status;
    void *kernel_file = NULL, *raw_map = NULL, *frame_bitmap = NULL;
    UINTN kernel_size = 0, map_size = AIOS_RAW_MAP_BYTES;
    UINTN frame_bitmap_size = 0;
    UINTN map_key = 0, descriptor_size = 0;
    UINT32 descriptor_version = 0;
    aios_elf64_image_t elf;
    aios_boot_info_t *boot = NULL;
    aios_memory_region_t *regions = NULL;
    uint64_t kernel_low, kernel_high;
    unsigned attempt;

    /* Initialize GNU-EFI globals directly; avoid helper routines whose
     * compiler target may exceed the x86-64 baseline CPU feature set. */
    ST = system_table;
    BS = system_table->BootServices;
    RT = system_table->RuntimeServices;
    debug_write("UEFI: entry\n");

    debug_write("UEFI: loading kernel\n");
    status = load_kernel(image, &kernel_file, &kernel_size);
    if (EFI_ERROR(status)) return fail(status, L"opening kernel.elf");
    debug_write("UEFI: kernel file loaded\n");

    debug_write("UEFI: validating ELF64\n");
    status = aios_elf64_parse(kernel_file, kernel_size, &elf) == AIOS_ELF64_OK
             ? EFI_SUCCESS : EFI_LOAD_ERROR;
    if (EFI_ERROR(status)) return fail(status, L"validating ELF64 kernel");
    debug_write("UEFI: ELF64 validated\n");

    debug_write("UEFI: placing kernel\n");
    status = place_kernel(kernel_file, &elf, &kernel_low, &kernel_high);
    if (EFI_ERROR(status)) return fail(status, L"placing kernel segments");
    debug_write("UEFI: kernel segments placed\n");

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

    status = allocate_frame_bitmap(raw_map, regions, &frame_bitmap,
                                   &frame_bitmap_size);
    if (EFI_ERROR(status)) return fail(status, L"allocating physical frame bitmap");
    debug_write("UEFI: frame bitmap allocated\n");

    memory_zero(boot, sizeof(*boot));
    boot->magic = AIOS_BOOT_INFO_MAGIC;
    boot->version = AIOS_BOOT_INFO_VERSION;
    boot->structure_size = sizeof(*boot);
    boot->kernel_physical_base = kernel_low;
    boot->kernel_virtual_base = kernel_low;
    boot->kernel_image_size = kernel_high - kernel_low;
    boot->rsdp_address = find_rsdp(system_table);
    boot->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_ADDRESS] =
        (uint64_t)(UINTN)frame_bitmap;
    boot->reserved[AIOS_BOOT_RESERVED_FRAME_BITMAP_SIZE] =
        (uint64_t)frame_bitmap_size;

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
    if (EFI_ERROR(status)) return fail(status, L"exiting boot services");
    debug_write("UEFI: ExitBootServices success\n");

    aios_uefi_jump_kernel(elf.entry, boot);
    for (;;) __asm__ __volatile__("cli; hlt");
}
