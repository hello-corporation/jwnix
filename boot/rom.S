.intel_syntax noprefix
#include "serial.inc"
.code16
.text
.equ kernel_entry, 0x7e00      /* .text in boot/boot.ld */

rom:
    cli
    mov ax, cs                 /* QEMU maps the ROM at F000:0000. */
    mov ds, ax
    uart_init
    mov si, offset message - rom
    uart_puts

    xor ax, ax
    mov es, ax
    mov di, offset kernel_entry
    mov si, offset kernel - rom
    mov cx, offset kernel_end - kernel
    rep movsb
    mov ds, ax
    ljmp 0, kernel_entry

message:
    .asciz "hello from the jwnix reset ROM\r\n"
kernel:
    .incbin "jwnix.img", 512   /* The disk image after its BIOS boot sector. */
kernel_end:

.org 0xfff0                    /* x86 reset vector, sixteen bytes from the end. */
    ljmp 0xf000, 0
.org 0x10000
