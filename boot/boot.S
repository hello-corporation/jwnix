.intel_syntax noprefix
#include "serial.inc"

/* BIOS begins in real mode with the boot drive in DL. */
.section .boot, "ax"
.code16
    ljmp 0, boot_start
boot_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    push dx                    /* BIOS boot drive */
    uart_init
    mov si, offset boot_message
    uart_puts
    pop dx
    sti

    mov si, offset disk_packet
    mov ah, 0x42
    int 0x13
    jc disk_error
    ljmp 0, _start

disk_error:
    mov si, offset disk_message
    uart_puts
    cli
1:
    hlt
    jmp 1b

disk_message:
    .asciz "jwnix: BIOS disk read failed\r\n"
boot_message:
    .asciz "hello from the BIOS boot sector\r\n"
.balign 4
disk_packet:
    .byte 16, 0
    .word kernel_sectors, _start, 0
    .quad 1
.org 510
    .word 0xaa55

/* Open A20, enter protected mode, and identity-map 2 MiB for long mode. */
.section .text.entry, "ax"
.global _start
_start:
    cli
    mov si, offset real_mode_message
    uart_puts
    in al, 0x92
    or al, 2
    and al, 0xfe
    out 0x92, al
    lgdt [gdtr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    ljmp 0x08, protected_mode

.code32
protected_mode:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    mov esi, offset protected_message
    uart_puts
    xor eax, eax
    mov edi, offset bss_start
    mov ecx, offset bss_end
    sub ecx, edi
    rep stosb

    mov dword ptr [pml4], offset pdpt + 3
    mov dword ptr [pdpt], offset directory + 3
    mov dword ptr [directory], 0x83

    mov eax, cr4
    or eax, 1 << 5          /* PAE */
    mov cr4, eax
    mov eax, offset pml4
    mov cr3, eax
    mov ecx, 0xc0000080     /* EFER */
    rdmsr
    or eax, 1 << 8          /* long mode enable */
    wrmsr
    mov eax, cr0
    or eax, 1 << 31         /* paging */
    mov cr0, eax
    ljmp 0x18, long_mode

.code64
long_mode:
    mov esp, 0x7c00
    call start_kernel

real_mode_message:
    .asciz "hello from the 16-bit kernel entry\r\n"
protected_message:
    .asciz "hello from 32-bit protected mode\r\n"

.balign 8
gdt:
    .quad 0
    .quad 0x00cf9a000000ffff    /* 32-bit code */
    .quad 0x00cf92000000ffff    /* data */
    .quad 0x00af9a000000ffff    /* 64-bit code */
gdtr:
    .word gdtr - gdt - 1
    .long gdt

.section .text
.global switch_stack, restart_stack, int80, trap

/* Switch the callee-saved registers and return on the other stack. */
switch_stack:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov [rdi], rsp
    mov rsp, rsi
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    ret

restart_stack:
    mov rsp, rdi
    call rsi

int80:
    push r11
    push r10
    push r9
    push r8
    push rdi
    push rsi
    push rdx
    push rcx
    push rbx
    mov rbx, rsp
    and rsp, -16
    cld
    mov rcx, rdx
    mov rdx, rsi
    mov rsi, rdi
    mov edi, eax
    call system_call
    mov rsp, rbx
    pop rbx
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop r8
    pop r9
    pop r10
    pop r11
    iretq

trap:
    cld
    and rsp, -16
    call kernel_trap

.bss
.balign 4096
pml4:      .skip 4096
pdpt:      .skip 4096
directory: .skip 4096

.section .note.GNU-stack, "", @progbits
