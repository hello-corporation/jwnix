BITS 64
default rel

section .text
global efi_enter_kernel, switch_stack, int80, trap
extern start_kernel, system_call, kernel_trap

efi_enter_kernel:
    cli
    cld
    lea rsp, [stack_top]
    mov esi, 1              ; GOP framebuffer
    call start_kernel

; The C ABI saves everything else across the call.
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

int80:
    ; Preserve the interrupted program's registers except for the result.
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

section .bss
align 16
    resb 16384
stack_top:

section .note.GNU-stack noalloc noexec nowrite progbits
