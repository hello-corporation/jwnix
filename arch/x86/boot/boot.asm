; The kernel follows this sector on floppy, CD, and hybrid USB.
BITS 16
section .boot progbits alloc exec nowrite align=1
extern _start, kernel_sectors

    jmp 0:start
start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    cld
    sti
    mov [drive], dl

    mov ax, 3
    int 0x10
    mov si, greeting
    call print

    mov di, kernel_sectors
.next:
    mov dl, [drive]
    mov si, packet
    test dl, 0x80
    jnz .hard_disk
    ; 1.44 MiB floppy geometry. Convert LBA to cylinder, head, sector.
    mov ax, [sector]
    div byte [track_size]
    mov cl, ah
    inc cl
    mov dh, al
    and dh, 1
    shr al, 1
    mov ch, al
    mov bx, [target]
    mov ax, 0x0201
    jmp .read
.hard_disk:
    mov ah, 0x42
.read:
    push di
    int 0x13
    pop di
    jc .error
    inc word [sector]
    add word [target], 512
    dec di
    jnz .next
    jmp 0:_start

.error:
    mov si, disk_error
    call print
    cli
.halt:
    hlt
    jmp .halt

print:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0e
    xor bx, bx
    int 0x10
    jmp print
.done:
    ret

greeting:   db "JasonWnix is booting...", 0
disk_error: db "Disk read error", 0
drive:      db 0
track_size: db 18
align 4
packet: db 16, 0
        dw 1
target: dw _start, 0
sector: dq 1

; The last 66 bytes form the partition table and signature on a USB disk.
times 446-($-$$) db 0
times 64 db 0
dw 0xaa55
