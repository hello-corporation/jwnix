.DELETE_ON_ERROR:

CC = cc
OBJCOPY = objcopy
QEMU = qemu-system-x86_64
PREFIX ?= /usr/local
CPPFLAGS += -Iinclude
CFLAGS ?= -Os -Wall -Wextra
KFLAGS = -ffreestanding -fno-pie -mno-red-zone -mgeneral-regs-only -fno-stack-protector

objects := $(addprefix .build/, boot/boot.o init/main.o init/rc.o \
    kernel/idt.o kernel/syscall.o kernel/task.o kernel/exec.o kernel/tty.o \
    fs/ramfs.o fs/file.o lib/string.o lib/io.o \
    usr/sh.o usr/vi.o usr/cc.o usr/cmd.o usr/lord.o)
efi := .build/efi/EFI/BOOT/BOOTX64.EFI
boot_files := jwnix.img .build/jwnix.rom .build/jwnix-option.rom $(efi)
launch = QEMU="$(QEMU)" OVMF="$(OVMF)" bin/jwnix

all: jwnix.img

install: $(boot_files)
	install -Dm755 bin/jwnix "$(DESTDIR)$(PREFIX)/bin/jwnix"
	install -Dm755 bin/relay "$(DESTDIR)$(PREFIX)/share/jwnix/relay"
	install -Dm644 completions/jwnix.bash "$(DESTDIR)$(PREFIX)/share/bash-completion/completions/jwnix"
	install -Dm644 $(efi) "$(DESTDIR)$(PREFIX)/share/jwnix/efi/EFI/BOOT/BOOTX64.EFI"
	install -m644 jwnix.img .build/jwnix.rom .build/jwnix-option.rom "$(DESTDIR)$(PREFIX)/share/jwnix/"

jwnix.img: .build/jwnix
	$(OBJCOPY) -O binary $< $@

.build/jwnix: boot/boot.ld $(objects)
	$(CC) -nostdlib -no-pie -Wl,--build-id=none,-z,noexecstack -T $< $(objects) -o $@

.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KFLAGS) -MMD -MP -c $< -o $@

.build/boot/%.o: boot/%.S
	@mkdir -p $(@D)
	$(CC) -c $< -o $@

.build/boot/boot.o .build/boot/option.o .build/boot/rom.o: boot/serial.inc
.build/boot/rom.o: jwnix.img

.build/jwnix.rom: .build/boot/rom.o
	$(OBJCOPY) -O binary -j .text $< $@

.build/jwnix-option.rom: .build/boot/option.o
	$(OBJCOPY) -O binary -j .text $< $@.unsigned
	python3 -c 'import sys; rom = sys.stdin.buffer.read(); sys.stdout.buffer.write(rom + bytes([-sum(rom) % 256]))' < $@.unsigned > $@

.build/efi.elf: .build/boot/efi.o
	$(LD) -Ttext=0x1000 -e efi_main $< -o $@

$(efi): .build/efi.elf
	@mkdir -p $(@D)
	$(OBJCOPY) -O pei-x86-64 --subsystem=efi-app --file-alignment=512 \
		--section-alignment=4096 -j .text -j .reloc $< $@

.build/init/rc.o: etc/rc
	@mkdir -p $(@D)
	$(LD) -r -b binary $< -o $@

ifneq ($(strip $(REV)),)
export REV
run run-lord:
	@set -eu; \
	commit=$$(git rev-parse --verify --end-of-options "$$REV^{commit}"); \
	tree=$$(mktemp -d); \
	trap 'rm -rf "$$tree"' 0; \
	git archive -o "$$tree/source.tar" "$$commit"; \
	mkdir "$$tree/src"; \
	tar -xf "$$tree/source.tar" -C "$$tree/src"; \
	$(MAKE) -C "$$tree/src" $@ REV=
else
run:
	$(launch) -- $(QEMUFLAGS)

run-lord:
	$(launch) --lord -- $(QEMUFLAGS)
endif

run-seabios:
	$(launch) --option-rom hello -- $(QEMUFLAGS)

run-rom:
	$(launch) --firmware rom -- $(QEMUFLAGS)

run-efi:
	$(launch) --firmware ovmf -- $(QEMUFLAGS)

smoke:
	QEMU="$(QEMU)" bin/smoke bin/jwnix -- $(QEMUFLAGS)

clean:
	rm -rf .build jwnix.img

.PHONY: all install run run-lord run-seabios run-rom run-efi smoke clean
-include $(objects:.o=.d)
