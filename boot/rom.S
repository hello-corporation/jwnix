.intel_syntax noprefix
#include "serial.inc"
#include "workspace.inc"
.code16
.text
.equ kernel_entry, 0x7e00      /* .text in boot/boot.ld */
.equ kernel_window, 0x10000 - kernel_entry

rom:
    cli
    xor ax, ax
    mov ss, ax
    mov esp, 0x7c00
    mov ax, cs                 /* QEMU maps the ROM at F000:0000. */
    mov ds, ax
    uart_init
    mov si, offset message - rom
    uart_puts
    mov si, offset kernel - rom + workspace_image_offset
    lodsw
    mov cx, ax
    workspace16 STAGE_RESET

    xor ax, ax
    mov es, ax
    mov di, offset kernel_entry
    mov si, offset kernel - rom
    mov cx, offset kernel_end - kernel
    cmp cx, kernel_window
    jbe copy_kernel
    mov cx, kernel_window
copy_kernel:
    rep movsb
    mov cx, offset kernel_end - kernel
    sub cx, kernel_window
    jbe kernel_loaded
    mov ax, 0x1000
    mov es, ax
    xor di, di
    rep movsb
kernel_loaded:
    xor ax, ax
    mov ds, ax
    mov es, ax
    ljmp 0, kernel_entry

message:
    .asciz "hello from the jwnix reset ROM\r\n"
kernel:
    .incbin "jwnix.img", 512   /* The disk image after its BIOS boot sector. */
kernel_end:

.org 0xfff0                    /* x86 reset vector, sixteen bytes from the end. */
    ljmp 0xf000, 0
.org 0x10000
