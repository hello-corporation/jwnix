#include "efi.h"
#include <common.h>
#include <framebuffer.h>
#include <io.h>

static const struct efi_guid gop_guid = {
    0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}
};
static const struct efi_guid acpi20_guid = {
    0x8868e871, 0xe4f1, 0x11d3, {0xbc, 0x22, 0x00, 0x80, 0xc7, 0x3c, 0x88, 0x81}
};

static bool bytes_equal(const void *a, const void *b, size_t size)
{
    const u8 *p = a, *q = b;
    while (size--)
        if (*p++ != *q++)
            return false;
    return true;
}

struct acpi_rsdp {
    char signature[8];
    u8 checksum;
    char oem[6];
    u8 revision;
    u32 rsdt, length;
    u64 xsdt;
} __attribute__((packed));

struct acpi_table_header {
    char signature[4];
    u32 length;
    u8 rest[28];
};

struct acpi_xsdt {
    struct acpi_table_header header;
    u64 entries[];
} __attribute__((packed));

static bool has_ps2_keyboard(const struct efi_system_table *system)
{
    const struct acpi_rsdp *rsdp = 0;
    for (size_t i = 0; i < system->table_count; i++) {
        if (bytes_equal(&system->tables[i].guid, &acpi20_guid, sizeof(acpi20_guid))) {
            rsdp = system->tables[i].table;
            break;
        }
    }
    if (!rsdp || !bytes_equal(rsdp->signature, "RSD PTR ", 8) || rsdp->revision < 2 ||
        rsdp->length < sizeof(*rsdp) || !rsdp->xsdt)
        return false;

    const struct acpi_xsdt *xsdt = (const void *)rsdp->xsdt;
    if (!bytes_equal(xsdt->header.signature, "XSDT", 4) ||
        xsdt->header.length < sizeof(xsdt->header))
        return false;

    bool has_8042 = false, has_pic = false;
    u32 entries = (xsdt->header.length - sizeof(xsdt->header)) / sizeof(u64);
    for (u32 i = 0; i < entries; i++) {
        const struct acpi_table_header *table = (const void *)xsdt->entries[i];
        const u8 *bytes = (const void *)table;
        if (!table)
            continue;
        /* Bit 1 of the FADT Boot Architecture Flags indicates an i8042. */
        if (bytes_equal(table->signature, "FACP", 4) && table->length >= 111)
            has_8042 = (bytes[109] & 2) != 0;
        /* Bit 0 of the MADT flags indicates a PC/AT-compatible PIC. */
        if (bytes_equal(table->signature, "APIC", 4) && table->length >= 44)
            has_pic = (bytes[40] & 1) != 0;
    }
    return has_8042 && has_pic;
}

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

extern void efi_enter_kernel(bool ps2_keyboard) __attribute__((noreturn));

efi_status EFIAPI efi_main(efi_handle image, struct efi_system_table *system)
{
    struct efi_boot_services *boot = system->boot_services;
    if (!init_graphics(boot)) {
        if (system->console_out)
            system->console_out->output_string(system->console_out,
                L"JasonWnix needs a 32-bit GOP framebuffer, 640x400 or larger.\r\n");
        return EFI_UNSUPPORTED;
    }

    bool ps2_keyboard = has_ps2_keyboard(system);
    efi_status status = leave_firmware(image, boot);
    if (status != EFI_SUCCESS)
        return status;
    efi_enter_kernel(ps2_keyboard);
}

struct idt_gate {
    u16 offset_low, selector;
    u8 ist, flags;
    u16 offset_middle;
    u32 offset_high, reserved;
};

static struct idt_gate idt[256];
extern void efi_keyboard_irq(void), efi_trap(void), pic_remap(void);

static struct idt_gate interrupt_gate(void (*handler)(void))
{
    u64 address = (u64)handler;
    u16 cs;
    asm volatile("mov %%cs, %0" : "=r"(cs));
    return (struct idt_gate) {
        .offset_low = address,
        .selector = cs,
        .flags = 0x8e,
        .offset_middle = address >> 16,
        .offset_high = address >> 32,
    };
}

void efi_start_kernel(bool ps2_keyboard)
{
    struct idt_gate trap = interrupt_gate(efi_trap);
    for (size_t i = 0; i < sizeof(idt) / sizeof(idt[0]); i++)
        idt[i] = trap;
    idt[0x21] = interrupt_gate(efi_keyboard_irq);

    const struct {
        u16 limit;
        u64 base;
    } __attribute__((packed)) idtr = { sizeof(idt) - 1, (u64)idt };
    asm volatile("lidt %0" : : "m"(idtr) : "memory");

    framebuffer_clear();
    terminal_set_fg_color(COLOR_GREEN);
    terminal_writestring("JasonWnix made it to long mode.\n");
    start_kernel();
    if (ps2_keyboard) {
        pic_remap();
        outb(0x21, 0xfd);
        outb(0xa1, 0xff);
        asm volatile("sti" : : : "memory");
    }
}
