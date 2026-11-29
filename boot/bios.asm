; The BIOS has loaded the kernel. Identity-map the first 2 MiB for long mode.
section .text.entry progbits alloc exec nowrite align=16
global _start
extern start_kernel, bss_start, bss_end, bios_programs

BITS 16
_start:
    cli
    in al, 0x92
    or al, 2                ; A20
    and al, 0xfe
    out 0x92, al
    lgdt [gdtr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:protected

BITS 32
protected:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    cld
    xor eax, eax
    mov edi, bss_start
    mov ecx, bss_end
    sub ecx, edi
    rep stosb

    mov dword [pml4], pdpt + 3
    mov dword [pdpt], directory + 3
    mov dword [directory], 0x83        ; present, writable, 2 MiB page

    mov eax, cr4
    or eax, 1 << 5          ; PAE
    mov cr4, eax
    mov eax, pml4
    mov cr3, eax
    mov ecx, 0xc0000080    ; EFER
    rdmsr
    or eax, 1 << 8          ; LME
    wrmsr
    mov eax, cr0
    or eax, 1 << 31         ; paging
    mov cr0, eax
    jmp 0x18:long_mode

BITS 64
long_mode:
    mov esp, 0x7c00
    mov edi, bios_programs
    xor esi, esi            ; VGA text
    mov edx, 1              ; PS/2 keyboard
    call start_kernel

align 8
gdt:
    dq 0                    ; null
    dq 0x00cf9a000000ffff   ; 32-bit code
    dq 0x00cf92000000ffff   ; data
    dq 0x00af9a000000ffff   ; 64-bit code
gdtr:
    dw gdtr - gdt - 1
    dd gdt

section .bss
align 4096
pml4:      resb 4096
pdpt:      resb 4096
directory: resb 4096
