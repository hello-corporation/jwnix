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
    .data : {
        *(.data .data.*)
        . = ALIGN(512);
    } :data

    kernel_sectors = (. - ADDR(.text)) / 512;
    ASSERT(SIZEOF(.boot) == 512, "BIOS boot sector must be 512 bytes")
    ASSERT(_start == ADDR(.text), "BIOS kernel entry must be at the start of .text")
    ASSERT(ADDR(.text) + kernel_sectors * 512 <= 0x10000,
           "BIOS disk read must stop at the end of the real-mode segment")

    .bss 0x100000 (NOLOAD) : {
        bss_start = .;
        *(.bss .bss.* COMMON)
        bss_end = .;
    } :data
    ASSERT(bss_end <= 0x200000, "Kernel must fit in the identity map")

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
