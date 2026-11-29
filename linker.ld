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
    ASSERT(kernel_sectors <= 63, "BIOS kernel must fit in the ISO's 32 KiB system area")

    .bss 0x100000 (NOLOAD) : {
        bss_start = .;
        *(.bss .bss.* COMMON)
        bss_end = .;
    } :data
    bios_programs = 0x1e0000;
    ASSERT(bss_end <= bios_programs, "BIOS kernel data must fit below the program area")

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
