.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

CC = gcc
NASM ?= nasm
OBJCOPY ?= objcopy
MKISOFS ?= mkisofs
QEMU ?= qemu-system-x86_64
QEMUFLAGS ?=

CPPFLAGS += -Iinclude -Ikernel -Idrivers
CFLAGS ?= -Os -Wall -Wextra
KERNEL_CFLAGS := -std=gnu11 -m64 -ffreestanding -fpie -mno-red-zone -fshort-wchar \
                 -mgeneral-regs-only -fno-stack-protector -fno-asynchronous-unwind-tables

OBJECTS := $(addprefix .build/,boot/entry64.o drivers/keyboard.o kernel/main.o \
           kernel/terminal.o kernel/framebuffer.o kernel/stdlib.o kernel/unix.o kernel/etc.o \
           usr/sh.o usr/cmd.o usr/vi.o usr/code.o usr/as.o usr/cc.o)
BIOS_OBJECTS := .build/boot/boot.o .build/boot/bios.o $(OBJECTS)
EFI_OBJECTS := .build/boot/efi.o $(OBJECTS)

.PHONY: all iso qemu run clean
all: jasonwnix
iso: jasonwnix.iso

.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KERNEL_CFLAGS) -MMD -MP -c $< -o $@

.build/%.o: %.asm
	@mkdir -p $(@D)
	$(NASM) -f elf64 -MD $(@:.o=.d) -o $@ $<

.build/kernel/etc.o: etc/hostname etc/motd

.build/bios.elf: linker.ld $(BIOS_OBJECTS)
	$(LD) -m elf_x86_64 -z noexecstack -T $< -o $@ $(BIOS_OBJECTS)

.build/bios.bin: .build/bios.elf
	$(OBJCOPY) -O binary $< $@

jasonwnix: .build/bios.bin
	cp $< $@
	truncate -s 1440K $@

.build/efi.elf: boot/efi.ld $(EFI_OBJECTS)
	$(LD) -m elf_x86_64 -pie --no-dynamic-linker -z noexecstack -z text -T $< -o $@ $(EFI_OBJECTS)

.build/BOOTX64.EFI: .build/efi.elf
	$(OBJCOPY) -O pei-x86-64 --subsystem efi-app --strip-all \
		-j .text -j .rodata -j .data -j .bss -j .reloc $< $@

.build/efi.img: .build/BOOTX64.EFI
	mformat -C -f 1440 -i $@ ::
	mmd -i $@ ::/EFI ::/EFI/BOOT
	mcopy -i $@ $< ::/EFI/BOOT/

.build/iso-mbr: boot/iso-mbr.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $< -o $@

jasonwnix.iso: jasonwnix .build/efi.img .build/iso-mbr
	@command -v "$(MKISOFS)" >/dev/null || { \
		printf '%s\n' 'Building the ISO requires mkisofs. Install cdrtools or set MKISOFS to its executable path.' >&2; \
		exit 1; \
	}
	"$(MKISOFS)" -quiet -V JWNIX -G .build/bios.bin -b bios.img -c boot.cat \
		-eltorito-alt-boot -eltorito-platform efi -b efi.img -no-emul-boot \
		-o $@ -graft-points bios.img=$< efi.img=.build/efi.img
	.build/iso-mbr $@

qemu: jasonwnix
	$(QEMU) -drive if=floppy,format=raw,file=$< -boot order=a $(QEMUFLAGS)

run: iso
	$(QEMU) -cdrom jasonwnix.iso -boot order=d $(QEMUFLAGS)

clean:
	rm -rf .build
	rm -f jasonwnix jasonwnix.iso

-include $(BIOS_OBJECTS:.o=.d) $(EFI_OBJECTS:.o=.d)
