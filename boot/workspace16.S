.intel_syntax noprefix
.code16
.section .text.workspace16_entry, "ax"
.global workspace16_entry
workspace16_entry:
    /* Give the 16-bit C code a single segment for code, data and stack. */
    push ds
    mov dx, ss
    mov ecx, esp
    mov bx, cs
    mov ds, bx
    mov ss, bx
    mov esp, 0xfff0
    push edx
    push ecx
    sub esp, 4                 /* 16-byte alignment before the C call. */
    movzx eax, ax
    push eax
    data32 call firmware_workspace
    add esp, 8
    pop ecx
    pop edx
    mov ss, dx
    mov esp, ecx
    pop ds
    retf

.section .note.GNU-stack, "", @progbits
