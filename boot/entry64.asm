BITS 64
default rel

; UEFI has already entered long mode. This entry runs after ExitBootServices.
section .text
global efi_enter_kernel, efi_keyboard_irq, efi_trap
extern efi_start_kernel, terminal_handle_keyboard_input

efi_enter_kernel:
    cli
    cld
    lea rsp, [stack_top]
    xor ebp, ebp
    call efi_start_kernel

idle:
    hlt
    jmp idle

efi_trap:
    cli
    jmp idle

efi_keyboard_irq:
    ; Long mode pushes a 40-byte frame from a 16-byte-aligned RSP.
    ; Saving the 9 caller-saved registers realigns the stack for the C call.
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11

    ; An IRQ can be pending even when the controller's buffer is empty.
    in al, 0x64
    test al, 1
    jz .acknowledge
    cld
    call terminal_handle_keyboard_input
.acknowledge:
    mov al, 0x20
    out 0x20, al
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq

section .bss
align 16
    resb 16384
stack_top:

section .note.GNU-stack noalloc noexec nowrite progbits
