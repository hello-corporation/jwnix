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

On x86-64 Linux, install GNU Make, GCC, GNU binutils, NASM, mtools,
`mkisofs` from cdrtools, and Python 3. The kernel is freestanding and
builds without a 32-bit libc.

```sh
make iso
```

`jasonwnix.iso` boots as a CD/DVD image or as a USB disk image with 64-bit
UEFI or legacy BIOS. Write it to a USB stick in raw image mode, which
replaces the stick's contents, and select the stick from your firmware's
boot menu. The UEFI executable is unsigned, so boot it with Secure Boot
disabled. UEFI video uses a 32-bit RGB or BGR GOP framebuffer of at least
640×400 pixels.

With QEMU installed, `make run` boots the ISO under SeaBIOS. `make` by
itself builds the original-style floppy image, `jasonwnix`, and `./build`
boots that image in QEMU. Both commands accept a QEMU binary override
through `QEMU`.

The BIOS path still runs the real-mode interrupt demos before jumping
to the 32-bit protected-mode kernel. The linker lays out the boot sector
and kernel in a single image. The UEFI path passes the framebuffer to
the 64-bit build of the C kernel and exits UEFI Boot Services. Both
paths reach “Successfully linked with C!” and use the PS/2 driver for
keyboard echo and the function-key colors on machines with legacy
keyboard interrupts.
