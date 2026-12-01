ENTRY(efi_main)

SECTIONS
{
    .text 0x1000 : {
        *(.text .text.*)
        *(.rodata .rodata.*)
    }
    .data ALIGN(4096) : {
        BYTE(0)
        *(.data .data.*)
        *(.bss .bss.* COMMON)
    }
    .reloc ALIGN(4096) : { KEEP(*(.reloc)) }

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
