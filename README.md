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

# dependencies
- GCC, GNU Make, GNU binutils, and NASM.
- qemu-system-x86
- some qemu ui, since they seem to ship separately on some distros. qemu-ui-gtk should work on linux.

## Booting in 64-bit mode

`make` builds the BIOS image, and `./build` boots it in QEMU.
`make efi` builds `jasonwnix-efi.img` with `EFI/BOOT/BOOTX64.EFI`.
`make iso` packages that image as a UEFI-bootable `jasonwnix.iso`.
The EFI image uses mtools, and the ISO target also uses `mkisofs`.

Use 64-bit UEFI with Secure Boot disabled and an RGB or BGR GOP mode of
at least 640×400. UEFI starts the loader in long mode. After exiting Boot
Services, the kernel switches stacks, installs a 64-bit interrupt table,
and writes to the framebuffer. Keyboard echo uses the existing PS/2 driver
when ACPI reports a PS/2 controller and a legacy PIC.
