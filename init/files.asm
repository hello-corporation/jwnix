section .rodata
global rootfs_files

; Each record is a terminated guest path, a byte count, and the file data.
%macro file 2
    db %1, 0
    dd %%end - %%data
%%data: incbin %2
%%end:
%endmacro

rootfs_files:
    file "/etc/hostname", "etc/hostname"
    file "/etc/motd", "etc/motd"
    file "/etc/path", "etc/path"
    file "/etc/worlds", "etc/worlds"
    file "/src/nsh/src/main.c", "usr/src/nsh/src/main.c"
    file "/src/nsh/Makefile", "usr/src/nsh/Makefile"
    file "/src/nsh/gen", "usr/src/nsh/gen"
    db 0
