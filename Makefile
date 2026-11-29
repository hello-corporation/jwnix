.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

CC = gcc
NASM ?= nasm
OBJCOPY ?= objcopy
MKISOFS ?= mkisofs
PYTHON ?= python3
QEMU ?= qemu-system-x86_64

CPPFLAGS += -Iinclude -Ikernel -Idrivers
CFLAGS ?= -Os -Wall -Wextra
KERNEL_CFLAGS := -std=gnu11 -ffreestanding -fno-stack-protector -mgeneral-regs-only \
                 -fno-asynchronous-unwind-tables -fno-unwind-tables
BIOS_CFLAGS := -m32 -fno-pic -fno-pie
EFI_CFLAGS := -m64 -fpie -mno-red-zone -fshort-wchar

include kernel/Makefile drivers/Makefile

BIOS_OBJECTS := $(addprefix .build/bios/,boot/boot.o kernel/entry32.o $(obj))
EFI_OBJECTS := $(addprefix .build/efi/,boot/efi.o boot/entry64.o kernel/framebuffer.o $(obj))
ISO_DIR := .build/iso

.PHONY: all iso run clean
all: jasonwnix
iso: jasonwnix.iso

.build/bios/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KERNEL_CFLAGS) $(BIOS_CFLAGS) -MMD -MP -c $< -o $@

.build/efi/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KERNEL_CFLAGS) $(EFI_CFLAGS) -MMD -MP -c $< -o $@

.build/bios/%.o: %.asm
	@mkdir -p $(@D)
	$(NASM) -f elf32 -MD $(@:.o=.d) -o $@ $<

.build/efi/%.o: %.asm
	@mkdir -p $(@D)
	$(NASM) -f elf64 -MD $(@:.o=.d) -o $@ $<

.build/bios.elf: linker.ld $(BIOS_OBJECTS)
	$(LD) -m elf_i386 -z noexecstack -T $< -o $@ $(BIOS_OBJECTS)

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

$(ISO_DIR)/bios.img: jasonwnix
	@mkdir -p $(@D)
	cp $< $@

$(ISO_DIR)/efi.img: .build/BOOTX64.EFI
	@mkdir -p $(@D)
	mformat -C -f 1440 -i $@ ::
	mmd -i $@ ::/EFI ::/EFI/BOOT
	mcopy -i $@ $< ::/EFI/BOOT/

jasonwnix.iso: .build/bios.bin $(ISO_DIR)/bios.img $(ISO_DIR)/efi.img boot/iso-mbr.py
	$(MKISOFS) -quiet -V JWNIX -G .build/bios.bin -b bios.img -c boot.cat \
		-eltorito-alt-boot -eltorito-platform efi -b efi.img -no-emul-boot -o $@ $(ISO_DIR)
	$(PYTHON) boot/iso-mbr.py $@

run: iso
	$(QEMU) -cdrom jasonwnix.iso -boot order=d

clean:
	rm -rf .build
	rm -f jasonwnix jasonwnix.iso

-include $(BIOS_OBJECTS:.o=.d) $(EFI_OBJECTS:.o=.d)
