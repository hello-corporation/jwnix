#include "efi.h"
#include <framebuffer.h>
#include <terminal.h>
#include <unix.h>

static const struct efi_guid gop_guid = {
    0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}
};

static bool usable_mode(const struct efi_gop_info *info)
{
    return info->pixel_format <= EFI_PIXEL_BGR &&
           info->width >= VGA_WIDTH * FONT_WIDTH && info->height >= VGA_HEIGHT * FONT_HEIGHT &&
           info->stride >= info->width;
}

static bool use_current_mode(const struct efi_gop_mode *mode)
{
    const struct efi_gop_info *info = mode->info;
    if (!info || mode->info_size < sizeof(*info) || !mode->framebuffer_base || !usable_mode(info) ||
        mode->framebuffer_size / sizeof(u32) / info->height < info->stride)
        return false;

    framebuffer_init((volatile u32 *)mode->framebuffer_base, info->width, info->height,
                     info->stride, info->pixel_format == EFI_PIXEL_RGB);
    return true;
}

static bool init_graphics(struct efi_boot_services *boot)
{
    struct efi_gop *gop;
    if (boot->locate_protocol(&gop_guid, 0, (void **)&gop) != EFI_SUCCESS)
        return false;
    if (use_current_mode(gop->mode))
        return true;

    for (u32 mode = 0; mode < gop->mode->max_mode; mode++) {
        struct efi_gop_info *info;
        size_t size;
        if (gop->query_mode(gop, mode, &size, &info) != EFI_SUCCESS)
            continue;
        bool usable = size >= sizeof(*info) && usable_mode(info);
        boot->free_pool(info);
        if (usable && gop->set_mode(gop, mode) == EFI_SUCCESS && use_current_mode(gop->mode))
            return true;
    }
    return false;
}

static efi_status leave_firmware(efi_handle image, struct efi_boot_services *boot)
{
    void *map = 0;
    size_t capacity = 0, key, descriptor_size;
    u32 descriptor_version;

    for (;;) {
        size_t size = capacity;
        efi_status status = boot->get_memory_map(&size, map, &key, &descriptor_size,
                                                &descriptor_version);
        if (status == EFI_BUFFER_TOO_SMALL) {
            if (map)
                boot->free_pool(map);
            /* Allocating the map may itself add descriptors. */
            capacity = size + 4096;
            status = boot->allocate_pool(EFI_LOADER_DATA, capacity, &map);
            if (status != EFI_SUCCESS)
                return status;
            continue;
        }
        if (status == EFI_SUCCESS) {
            status = boot->exit_boot_services(image, key);
            if (status == EFI_SUCCESS)
                return status;
            /* After the first attempt, only memory-map/allocation calls are safe. */
            if (status == EFI_INVALID_PARAMETER)
                continue;
        }
        if (map)
            boot->free_pool(map);
        return status;
    }
}

extern _Noreturn void efi_enter_kernel(void *programs);

efi_status EFIAPI efi_main(efi_handle image, struct efi_system_table *system)
{
    struct efi_boot_services *boot = system->boot_services;
    if (!init_graphics(boot)) {
        if (system->console_out)
            system->console_out->output_string(system->console_out,
                L"JasonWnix needs a 32-bit GOP framebuffer, 640x400 or larger.\r\n");
        return EFI_UNSUPPORTED;
    }

    u64 programs;
    size_t pages = (TASKS * FILE_BYTES + 4095) / 4096;
    efi_status status = boot->allocate_pages(0, EFI_LOADER_CODE, pages, &programs);
    if (status != EFI_SUCCESS)
        return status;
    status = leave_firmware(image, boot);
    if (status != EFI_SUCCESS) {
        boot->free_pages(programs, pages);
        return status;
    }
    efi_enter_kernel((void *)programs);
}
