# jwnix

jwnix is an educational x86-64 system with a Unix shell, a RAM filesystem,
a small vi editor, and its own assembler and C compiler.
[Project history](Documentation/history)

## Boot

On x86-64 Linux, install GNU Make, GCC with `-Oz` support, GNU binutils,
and NASM. Install mtools and cdrtools for the ISO, and QEMU to run it.

```sh
make qemu    # boot the BIOS floppy in QEMU
make iso     # build jasonwnix.iso for BIOS and 64-bit UEFI
make run     # boot the ISO in QEMU, also the default for make
make smoke   # check the ISO over the serial console with Python 3
```

At the `@` prompt, try this session. Files live in RAM until reboot.

```sh
cd /tmp
echo hello > letter
echo again >> letter
cat letter | cat
```

## Manual

Read the manual pages from the checkout with the host's `man` command.

```sh
man -M "$PWD/usr/man" 7 jwnix
man -M "$PWD/usr/man" 8 boot
man -M "$PWD/usr/man" 1 sh
man -M "$PWD/usr/man" 2 syscall
```

Start with the system overview and boot instructions. The command pages cover
the shell, editor, native tools, and optional COM2 relay. Section 5 covers
`a.out`, `/etc/path`, and `/etc/worlds`. [Manual pages](usr/man)

## Source

Start at [init/main.c](init/main.c). Firmware entry is under `arch/x86/boot`,
terminal code under `drivers/tty`, files and pipes under `fs`, and tasks,
loading, and system calls under `kernel`. Commands and the shell launcher
live under `usr/src`.
