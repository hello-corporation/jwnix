ENTRY(efi_main)

SECTIONS
{
    /* PE section RVAs are page-aligned, with the headers on the first page. */
    .text 0x1000 : { *(.text .text.*) }
    .rodata ALIGN(4096) : { *(.rodata .rodata.*) }
    .data ALIGN(4096) : { *(.data .data.*) }
    .bss ALIGN(4096) (NOLOAD) : { *(.bss .bss.* COMMON) }

    /* A PE relocation block with only ABSOLUTE (no-op) entries. All code
       and data are already position-independent, so there are no fixups. */
    .reloc ALIGN(4096) : {
        LONG(ADDR(.text))
        LONG(12)
        SHORT(0)
        SHORT(0)
    }
    .rela.dyn : { *(.rela.dyn) }
    ASSERT(SIZEOF(.rela.dyn) == 0, "EFI image must be position independent")

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
