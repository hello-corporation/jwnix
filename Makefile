.DEFAULT_GOAL := default
.DELETE_ON_ERROR:

QEMU ?= qemu-system-x86_64
QOPT ?= $(QEMUFLAGS)
CC = cc
AS = nasm
OBJCOPY = objcopy
MKISOFS = mkisofs

CPPFLAGS += -Iinclude
CFLAGS ?= -Oz -Wall -Wextra
KERNEL_CFLAGS := -std=gnu11 -m64 -ffreestanding -fpie -flto -mno-red-zone -fshort-wchar \
                 -mgeneral-regs-only -fno-stack-protector -fno-asynchronous-unwind-tables
KERNEL_LDFLAGS := -nostdlib -Wl,-z,noexecstack,--build-id=none

BOOT := arch/x86/boot
OBJECTS := $(addprefix .build/, \
    $(BOOT)/entry64.o arch/x86/idt.o \
    drivers/tty/keyboard.o drivers/tty/framebuffer.o drivers/tty/terminal.o \
    drivers/tty/n_tty.o drivers/tty/uart.o \
    init/main.o init/rootfs.o init/files.o \
    kernel/task.o kernel/exec.o kernel/syscall.o fs/ramfs.o fs/file.o \
    lib/string.o lib/print.o \
    usr/src/cmd/sh/main.o usr/src/cmd/sh/parse.o usr/src/cmd/sh/complete.o \
    usr/src/cmd/cmd.o usr/src/cmd/vi.o usr/src/cmd/code.o usr/src/cmd/as.o \
    usr/src/cmd/cc.o usr/src/cmd/lord.o usr/src/cmd/universe.o usr/src/cmd/make.o)
BIOS_OBJECTS := .build/$(BOOT)/boot.o .build/$(BOOT)/bios.o $(OBJECTS)
EFI_OBJECTS := .build/$(BOOT)/efi.o $(OBJECTS)

.PHONY: default all boot boot-iso boot-bin bin iso qemu run clean \
        smoke smoke-lord smoke-gen run-lord

default: boot
all: iso
boot: boot-iso
boot-iso: run
boot-bin: bin run
bin: jasonwnix
iso: jasonwnix.iso

.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KERNEL_CFLAGS) -MMD -MP -c $< -o $@

.build/%.o: %.asm Makefile
	@mkdir -p $(@D)
	$(AS) -f elf64 -MD $(@:.o=.d) -MP -o $@ $<

.build/bios.elf: $(BOOT)/bios.ld $(BIOS_OBJECTS)
	$(CC) $(CFLAGS) $(KERNEL_CFLAGS) $(KERNEL_LDFLAGS) -no-pie -T $< -o $@ $(BIOS_OBJECTS)

.build/bios.bin: .build/bios.elf
	$(OBJCOPY) -O binary $< $@

jasonwnix: .build/bios.bin
	cp $< $@
	truncate -s 1440K $@

.build/efi.elf: $(BOOT)/efi.ld $(EFI_OBJECTS)
	$(CC) $(CFLAGS) $(KERNEL_CFLAGS) $(KERNEL_LDFLAGS) \
		-pie -Wl,--no-dynamic-linker,-z,text -T $< -o $@ $(EFI_OBJECTS)

.build/BOOTX64.EFI: .build/efi.elf
	$(OBJCOPY) -O pei-x86-64 --subsystem efi-app --strip-all \
		-j .text -j .rodata -j .data -j .bss -j .reloc $< $@

.build/efi.img: .build/BOOTX64.EFI
	mformat -C -f 1440 -i $@ ::
	mmd -i $@ ::/EFI ::/EFI/BOOT
	mcopy -i $@ $< ::/EFI/BOOT/

.build/iso-mbr: scripts/iso-mbr.c Makefile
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
	$(QEMU) -drive if=floppy,format=raw,file=$< -boot order=a $(QOPT)

run: iso
	$(QEMU) -cdrom jasonwnix.iso -boot order=d $(QOPT)

smoke: iso
	@bin/smoke "$(QEMU)" jasonwnix.iso

smoke-lord: iso
	@bin/smoke "$(QEMU)" jasonwnix.iso --lord "$(or $(LORD),lord)"

smoke-gen: iso
	@bin/smoke "$(QEMU)" jasonwnix.iso --lord "$(or $(LORD),lord)" --generate

run-lord: iso
	@bin/smoke "$(QEMU)" jasonwnix.iso --lord "$(or $(LORD),lord)" --interactive

clean:
	rm -rf .build
	rm -f jasonwnix jasonwnix.iso

-include $(sort $(BIOS_OBJECTS:.o=.d) $(EFI_OBJECTS:.o=.d))
