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
        . = ALIGN(512);
        workspace16_header = .;
        *(.rodata.workspace16)
        workspace16_end = .;
        *(.text .text.*)
    } :text
    .rodata : { *(.rodata .rodata.*) } :text
    .data : {
        *(.data .data.*)
        . = ALIGN(512);
    } :data

    kernel_sectors = (. - ADDR(.text)) / 512;
    kernel_first_sectors = MIN(kernel_sectors, (0x10000 - ADDR(.text)) / 512);
    kernel_tail_sectors = kernel_sectors - kernel_first_sectors;
    kernel_tail_lba = 1 + kernel_first_sectors;
    ASSERT(SIZEOF(.boot) == 512, "BIOS boot sector must be 512 bytes")
    ASSERT(_start == ADDR(.text), "BIOS kernel entry must be at the start of .text")
    ASSERT(workspace16_header == ADDR(.text) + 512, "Reset ROM expects the workspace in the second kernel sector")
    ASSERT(workspace16_end <= 0x10000, "The real-mode workspace image must fit below 64 KiB")
    ASSERT(kernel_tail_sectors <= 127, "The second BIOS disk read must fit in one segment")

    .bss 0x100000 (NOLOAD) : {
        bss_start = .;
        *(.bss .bss.* COMMON)
        bss_end = .;
    } :data
    ASSERT(bss_end <= 0x200000, "Kernel must fit in the identity map")

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
