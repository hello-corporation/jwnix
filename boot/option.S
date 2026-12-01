.intel_syntax noprefix
#include "serial.inc"
.code16
.text
rom:
    .word 0xaa55
    .byte 1                    /* One 512-byte block, including checksum. */
    pushf
    pusha
    push ds
    push cs
    pop ds
    uart_init
    mov si, offset message - rom
    uart_puts
    pop ds
    popa
    popf
    retf

message:
    .asciz "hello from the SeaBIOS option ROM\r\n"
.org 511                       /* The build appends the checksum byte. */
