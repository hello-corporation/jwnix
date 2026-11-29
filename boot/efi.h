#ifndef JWNIX_EFI_H
#define JWNIX_EFI_H

#include <types.h>

/* The x64 firmware ABI passes arguments in different registers from our C. */
#define EFIAPI __attribute__((ms_abi))
typedef u64 efi_status;
typedef void *efi_handle;

#define EFI_SUCCESS            0
#define EFI_INVALID_PARAMETER  ((1ull << 63) | 2)
#define EFI_UNSUPPORTED        ((1ull << 63) | 3)
#define EFI_BUFFER_TOO_SMALL   ((1ull << 63) | 5)
#define EFI_LOADER_CODE        1
#define EFI_LOADER_DATA        2

struct efi_guid {
    u32 a;
    u16 b, c;
    u8 d[8];
};

struct efi_header {
    u64 signature;
    u32 revision, header_size, crc32, reserved;
};

/* Entries through LocateProtocol, in firmware table order. */
struct efi_boot_services {
    struct efi_header header;
    void *raise_tpl, *restore_tpl;
    efi_status (EFIAPI *allocate_pages)(u32, u32, size_t, u64 *);
    efi_status (EFIAPI *free_pages)(u64, size_t);
    efi_status (EFIAPI *get_memory_map)(size_t *, void *, size_t *, size_t *, u32 *);
    efi_status (EFIAPI *allocate_pool)(u32, size_t, void **);
    efi_status (EFIAPI *free_pool)(void *);
    void *create_event, *set_timer, *wait_for_event, *signal_event, *close_event, *check_event;
    void *install_protocol_interface, *reinstall_protocol_interface, *uninstall_protocol_interface;
    void *handle_protocol, *reserved, *register_protocol_notify, *locate_handle, *locate_device_path;
    void *install_configuration_table, *load_image, *start_image, *exit, *unload_image;
    efi_status (EFIAPI *exit_boot_services)(efi_handle, size_t);
    void *get_next_monotonic_count, *stall, *set_watchdog_timer, *connect_controller;
    void *disconnect_controller, *open_protocol, *close_protocol, *open_protocol_information;
    void *protocols_per_handle, *locate_handle_buffer;
    efi_status (EFIAPI *locate_protocol)(const struct efi_guid *, void *, void **);
};

struct efi_text_output {
    void *reset;
    efi_status (EFIAPI *output_string)(struct efi_text_output *, const u16 *);
};

struct efi_config_table {
    struct efi_guid guid;
    void *table;
};

struct efi_system_table {
    struct efi_header header;
    u16 *firmware_vendor;
    u32 firmware_revision;
    efi_handle console_in_handle;
    void *console_in;
    efi_handle console_out_handle;
    struct efi_text_output *console_out;
    efi_handle standard_error_handle;
    struct efi_text_output *standard_error;
    void *runtime_services;
    struct efi_boot_services *boot_services;
    size_t table_count;
    struct efi_config_table *tables;
};

enum efi_pixel_format {
    EFI_PIXEL_RGB,
    EFI_PIXEL_BGR,
    EFI_PIXEL_BIT_MASK,
    EFI_PIXEL_BLT_ONLY
};

struct efi_gop_info {
    u32 version, width, height, pixel_format;
    u32 red_mask, green_mask, blue_mask, reserved_mask;
    u32 stride;
};

struct efi_gop_mode {
    u32 max_mode, mode;
    struct efi_gop_info *info;
    size_t info_size;
    u64 framebuffer_base;
    size_t framebuffer_size;
};

struct efi_gop {
    efi_status (EFIAPI *query_mode)(struct efi_gop *, u32, size_t *, struct efi_gop_info **);
    efi_status (EFIAPI *set_mode)(struct efi_gop *, u32);
    void *blt;
    struct efi_gop_mode *mode;
};

#endif
