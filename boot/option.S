.intel_syntax noprefix
#include "serial.inc"
#include "workspace.inc"
.code16
.text
rom:
    .word 0xaa55
    .byte (rom_end - rom) / 512
    pushf
    pusha
    push ds
    push cs
    pop ds
    uart_init
    mov si, offset message - rom
    uart_puts
    mov si, offset workspace_image - rom
    mov cx, offset workspace_end - workspace_image
    workspace16 STAGE_OPTION
    pop ds
    popa
    popf
    retf

message:
    .asciz "hello from the SeaBIOS option ROM\r\n"
workspace_image:
    .incbin ".build/workspace16.bin"
workspace_end:
    .byte 0                    /* Reserve the last byte for the checksum. */
    .balign 512, 0
rom_end:
