PHDRS
{
    code PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    . = workspace_base;
    .text : {
        KEEP(*(.text.workspace16_entry))
        KEEP(*(.text.firmware_workspace))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } :code
    .data : {
        BYTE(0)
        *(.data .data.*)
        *(.bss .bss.* COMMON)
    } :data
    ASSERT(. <= workspace_base + 0x8000, "Firmware workspace must leave room for its stack")

    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
