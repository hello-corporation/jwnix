/* Early COM1 output. uart_puts reads DS:SI or DS:ESI and clobbers AX and DX. */
.macro uart_init
    mov dx, 0x3fb
    mov al, 0x80
    out dx, al
    mov dx, 0x3f8
    mov al, 1
    out dx, al
    inc dx
    xor al, al
    out dx, al
    mov dx, 0x3fb
    mov al, 3
    out dx, al
    mov dx, 0x3f9
    xor al, al
    out dx, al
.endm

.macro uart_puts
    cld
1:
    lodsb
    test al, al
    jz 3f
    mov ah, al
    mov dx, 0x3fd
2:
    in al, dx
    test al, 0x20
    jz 2b
    mov dx, 0x3f8
    mov al, ah
    out dx, al
    jmp 1b
3:
.endm
