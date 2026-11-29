; The BIOS loads this sector at 0x7c00. The linker puts the protected-mode
; kernel in the sectors immediately after it, at the addresses we load below.

BITS 16
section .boot progbits alloc exec nowrite align=1
extern _start, kernel_sectors

    jmp 0x0000:start

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    cld
    mov [drive], dl
    sti

    mov ax, 0x0003              ; Set 80x25 color text mode and clear the screen.
    int 0x10

    ; Sector numbers are one-based. The linker limits this read to a single
    ; 18-sector track so it works on both floppy and El Torito floppy emulation.
    mov si, 3
.read_kernel:
    xor ax, ax
    mov es, ax
    mov bx, _start
    mov cx, 2                   ; Cylinder 0, sector 2
    xor dh, dh                  ; Head 0
    mov dl, [drive]
    mov ax, 0x0200 + kernel_sectors
    int 0x13
    jnc .loaded
    xor ax, ax                  ; Reset the drive before retrying.
    mov dl, [drive]
    int 0x13
    dec si
    jnz .read_kernel
    mov si, disk_error
    call printmsg
    cli
.halt:
    hlt
    jmp .halt

.loaded:
    cli
    mov si, initmsg
    call printmsg

    ; Write "OK!" at the end of the top row to test real-mode interrupts.
    ; Do this after the last firmware call, since the demos replace BIOS vectors.
    call fill_interrupt_vector_table
    call test_real_mode_interrupts

    lgdt [GDTR32]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x0008:_start

%include "boot/gdt.asm"
%include "boot/interrupt16.asm"

printmsg:
    mov ax, 0xb800
    mov es, ax
    xor di, di
    mov ah, 0x07
.next:
    lodsb
    test al, al
    jz .done
    stosw
    jmp .next
.done:
    ret

initmsg:    db "JasonWnix is booting...", 0
disk_error: db "Could not read the JasonWnix kernel.", 0
drive:      db 0

; The ISO also uses this sector as its MBR when booted from USB.
times 446-($-$$) db 0
times 64 db 0
dw 0xaa55
