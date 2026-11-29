ENTRY(_start)

PHDRS
{
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    .boot 0x7c00 : { *(.boot) } :text

    .text 0x7e00 : {
        *(.text.entry)
        *(.text .text.*)
    } :text
    .rodata : { *(.rodata .rodata.*) } :text
    .data : { *(.data .data.*) } :data

    kernel_sectors = (. - ADDR(.text) + 511) / 512;
    ASSERT(SIZEOF(.boot) == 512, "BIOS boot sector must be 512 bytes")
    ASSERT(_start == ADDR(.text), "BIOS kernel entry must be at the start of .text")
    ASSERT(kernel_sectors <= 17, "BIOS kernel must fit after the boot sector on the first floppy track")

    .bss (NOLOAD) : {
        bss_start = .;
        *(.bss .bss.* COMMON)
        bss_end = .;
    } :data

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
