.intel_syntax noprefix
#include <firmware.h>
.text
.global efi_main
efi_main:
    push rbx
    push rdi                   /* Preserve the EFI ABI's nonvolatile registers. */
    push rsi
    sub rsp, 48                /* x64 EFI shadow space and two locals. */
    mov rbx, rdx               /* EFI_SYSTEM_TABLE */
    mov edi, STAGE_EFI
    call firmware_workspace
    test eax, eax
    jnz returned

    mov rcx, [rbx + 64]        /* ConOut */
    lea rdx, [rip + message]
    call [rcx + 8]             /* OutputString */

    mov rax, [rbx + 48]        /* ConIn */
    mov rax, [rax + 16]        /* WaitForKey event */
    mov [rsp + 32], rax
    lea rdx, [rsp + 32]        /* Event array */
    lea r8, [rsp + 40]         /* Signaled index */
    mov ecx, 1
    mov rax, [rbx + 96]        /* BootServices */
    call [rax + 96]            /* WaitForEvent */
    test rax, rax
    jnz done

    mov rcx, [rbx + 48]        /* ConIn */
    lea rdx, [rsp + 40]        /* EFI_INPUT_KEY */
    call [rcx + 8]             /* ReadKeyStroke */
    test rax, rax
    jnz done
    cmp word ptr [rsp + 40], 0x17 /* Escape scan code */
    jne done

    mov rax, [rbx + 88]        /* RuntimeServices */
    mov ecx, 2                /* EfiResetShutdown */
    xor edx, edx
    xor r8d, r8d
    xor r9d, r9d
    call [rax + 104]           /* ResetSystem */
    jmp done
returned:
    xor eax, eax               /* EFI_SUCCESS. */
done:
    add rsp, 48
    pop rsi
    pop rdi
    pop rbx
    ret

message:
    .short 'h', 'e', 'l', 'l', 'o', ' ', 'f', 'r', 'o', 'm', ' ', 'E', 'F', 'I', 13, 10
    .short 'E', 's', 'c', ' ', 's', 'h', 'u', 't', 's', ' ', 'd', 'o', 'w', 'n', ' ', 'Q', 'E', 'M', 'U', '.', 13, 10
    .short 'A', 'n', 'y', ' ', 'o', 't', 'h', 'e', 'r', ' ', 'k', 'e', 'y', ' ', 'r', 'e', 't', 'u', 'r', 'n', 's', ' '
    .short 't', 'o', ' ', 'O', 'V', 'M', 'F', '.', 13, 10, 0

/* The code is position independent. A no-op block lets EFI relocate it. */
.section .reloc, "a"
    .long 0, 12
    .short 0, 0

.section .note.GNU-stack, "", @progbits
