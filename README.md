# jwnix

A small x86-64 Unix you can boot in a terminal. It has a shell, a RAM
filesystem, pipes, vi, and a C compiler small enough to read. Programs
use `int 0x80` to open files, write to pipes, and replace themselves.

On x86-64 Linux, build with GNU Make, GCC, and GNU binutils. QEMU boots
the BIOS disk image and puts the serial console in your terminal.

```sh
make run
```

At the `@` prompt, try making a program.

```sh
cd /tmp
echo 'int main() { puts("hello"); return 0; }' > hello.c
vi hello.c
cc hello.c
exec ./a.out
```

In `vi`, press `i` to edit, then Escape and `:wq` to save. When the
program returns, init starts a fresh shell. Ctrl-A then X exits QEMU.

## Ask a model

`make run-lord` uses Python 3 to connect COM2 to the host's `lord`
command. Use `LORD=/path/to/lord` to choose the executable. Provider
selection and authentication happen on the host.

```sh
echo 'Why does a pipe need an end-of-file?' | lord
```

## Boot a revision

Commit changes to the kernel or `etc/rc` as ordinary source changes.
`make run REV=HEAD^` builds and boots the parent commit from a temporary
Git archive. Files created inside jwnix live in RAM until reboot.

## Read the source

`boot/boot.S` takes you from the first disk sector to `init/main.c`.
Follow an `exec` from `usr/sh.c` into `kernel/exec.c` or a pipe from
the shell into `fs/file.c`.

```sh
man -M "$PWD/usr/man" 7 jwnix
man -M "$PWD/usr/man" 2 syscall
make smoke
```
