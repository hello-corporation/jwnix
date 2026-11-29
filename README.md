# The worst kernel ever (:

jwnix. (Pronounced "jason double unix").

This is a project I wrote back in 2014 to procrastinate from grad school.

It's intended more as an educational project than an actual OS kernel.

The basic idea is that if you start programming, like I did, by first getting interested in Linux, then learning about how to use the shell, then learning some high level languages like Python, and eventually some lower level languages like C, then learning Assembly to try to understand how C does all those supposedly simple things like "printing a single character to the screen," then realizing that about 90% of the magic seems to be hidden behind this whole `int 0x80` thing, soon finding yourself learning about the Linux kernel (where you develop a bad habit of typing `printk` even in userland code forever and ever after), and -- seeing as the kernel is a pretty damn sizable project these days -- if, in an attempt to understand it from first principles you end up studying earlier and earlier kernels until you get back to the wonderful hackerish badassery of linux-0.01 (praise be upon its inline assembly, amen) you might find yourself writing something like the code in this repo.

The basic idea (wait, that's how the last paragraph started... oh well, whatever) is to approach your computer like the great mythical hackers of old used to, as a dead piece of metal with no operating system or software, and then learn enough that you can start writing code that'll turn it into an actual computer type thing starting from nothing but the aforementioned dead piece of metal and its (unfortunately-not-always-possible-to-replace) firmware.

In other words: you've got an x86 processor, it starts up in 16 bit real mode, the BIOS loads your code at 0x7c00, ready set go! :D

Along the way, you'll learn important lifelong lessons like:

1. How to print a single character to the screen
2. Goto considered harmful, and
3. Protected mode is a bitch

Enjoy! :)

## Build and boot

On x86-64 Linux, install GNU Make, GCC, GNU binutils, NASM, and QEMU.
The ISO also needs mtools and `mkisofs` from cdrtools.
Set `MKISOFS` to the executable path if it lives outside `PATH`.

```sh
make qemu   # build and boot the floppy
make iso    # build jasonwnix.iso
make run    # boot the ISO in QEMU
```

`make` builds the `jasonwnix` floppy image. `QEMU` selects the emulator and
`QEMUFLAGS` passes it extra arguments. For a terminal session, use
`make qemu QEMUFLAGS=-nographic` and press Ctrl-A then X to leave QEMU.

`jasonwnix.iso` boots from CD/DVD or a USB stick written in raw image mode.
Both BIOS and 64-bit UEFI start the same kernel. UEFI needs Secure Boot
disabled and a 32-bit RGB or BGR GOP framebuffer of at least 640×400.
The console accepts a PS/2 keyboard or COM1 at 115200 baud.

## At the `@` prompt

```sh
cd /tmp
echo hello > letter
echo again >> letter
cat < letter | cat
ls
rm letter
```

Run `sh file` to read a script or `sh -c 'echo hello | cat'` to run a command.
Use Ctrl-D to finish typing into `cat` or leave a nested `sh`. Commands may
use `<`, `>`, or `>>` anywhere in a pipeline. Both `|` and `^` make a pipe.

The shell adapts the early Toybox command loop and parser to jwnix's task
and file tables, with the `@` prompt and `/bin` lookup of early Unix.
[Toybox source](https://github.com/landley/toybox/blob/39678e981ab1328ea2c47705623c50dad23369b7/toys/pending/sh.c)

## Make an `a.out`

```sh
echo 'int main() { puts("hello from C"); return 0; }' > hello.c
cc hello.c
./a.out
```

`cc` accepts one `int main` with local integers, assignments, `+`, `-`, `*`,
parentheses, `return`, `puts` with string literals, and `putchar`.

Enter `cat > hello.s`, type these lines, then press Ctrl-D on an empty line.

```asm
mov eax, 1
mov edi, 1
lea rsi, message
mov edx, 14
int 0x80
xor eax, eax
ret
message: db "hello from as\n"
```

```sh
as -o hello hello.s
./hello | cat
```

`as` understands labels, `db`, the eight original registers in their 32-bit
and 64-bit forms, `mov`, `lea reg, label`, `add`, `sub`, `xor`, `cmp`,
`push`, `pop`, `jmp`, `jz`, `jnz`, `call`, `int`, `ret`, and `nop`.
Both tools accept `-o file` and use `-` to read source from standard input.

An executable starts with `JWNX` followed by position-independent x86-64
code. Entry and return follow the System V AMD64 calling convention.
`int 0x80` takes the call number in `eax` and arguments in `rdi`, `rsi`,
and `rdx`. Calls 0 and 1 read and write using a descriptor, a buffer, and a
byte count. Call 60 exits with a status. `int 0x80` returns in `rax` and
preserves the other general-purpose registers.

The file table and blocking ring-buffer pipes take after Linux 0.01. Eight
tasks share one address space and switch stacks when they wait. Files are
limited to 8 KiB each and live in RAM until reboot.
