#include <firmware.h>

/* The early workspace runs in conventional RAM, even when called from ROM. */
.equ workspace_address, WORKSPACE_ADDRESS
.equ workspace_segment, workspace_address >> 4
.equ workspace_image_offset, 512 /* The second sector of the kernel payload. */

/* DS:SI points at CX bytes of workspace code in the current image. */
.macro workspace16 stage
    pushf
    cli
    pushad
    push es
    mov ax, workspace_segment
    mov es, ax
    xor di, di
    cld
    rep movsb
    mov ax, \stage
    lcall workspace_segment, 0
    pop es
    popad
    popf
.endm
