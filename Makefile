.DELETE_ON_ERROR:

CC = cc
OBJCOPY = objcopy
QEMU = qemu-system-x86_64
PREFIX ?= /usr/local
CPPFLAGS += -Iinclude
CFLAGS ?= -Os -Wall -Wextra
KFLAGS = -ffreestanding -fno-pie -mno-red-zone -mgeneral-regs-only -fno-stack-protector
FIRMWARE_FLAGS = $(KFLAGS) -ffunction-sections -fdata-sections
workspace_address = 0x70000

objects := $(addprefix .build/, boot/boot.o init/main.o init/rc.o \
    kernel/idt.o kernel/syscall.o kernel/task.o kernel/exec.o kernel/shaddai.o \
    fs/ramfs.o fs/file.o lib/string.o lib/io.o lib/tty.o lib/fw_cfg.o \
    usr/sh.o usr/vi.o usr/cc.o usr/cmd.o usr/lord.o usr/shaddai.o)
firmware := boot/workspace.o lib/fw_cfg.o lib/io.o lib/string.o lib/tty.o \
    usr/cmd.o usr/shaddai.o usr/vi.o
workspace16 := $(addprefix .build/16/, $(firmware))
workspace32 := $(addprefix .build/32/, $(firmware))
workspace_efi := $(addprefix .build/efi/, $(firmware))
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

$(workspace16): .build/16/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FIRMWARE_FLAGS) -m16 -MMD -MP -c $< -o $@

$(workspace32): .build/32/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FIRMWARE_FLAGS) -m32 -MMD -MP -c $< -o $@

$(workspace_efi): .build/efi/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FIRMWARE_FLAGS) -fpie -MMD -MP -c $< -o $@

.build/boot/%.o: boot/%.S Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -DWORKSPACE_ADDRESS=$(workspace_address) -MMD -MP -c $< -o $@

.build/boot/workspace16.o: boot/workspace16.S
	@mkdir -p $(@D)
	$(CC) -m32 -c $< -o $@

.build/boot/boot.o .build/boot/option.o: .build/workspace16.bin
.build/boot/boot.o: .build/workspace32.bin
.build/boot/rom.o: jwnix.img

.build/workspace16.elf: boot/workspace.ld .build/boot/workspace16.o $(workspace16)
	$(LD) -m elf_i386 --gc-sections --defsym=workspace_base=0 -T $^ -e workspace16_entry -o $@

.build/workspace32.elf: boot/workspace.ld $(workspace32)
	$(LD) -m elf_i386 --gc-sections --defsym=workspace_base=$(workspace_address) -T $^ -e firmware_workspace -o $@

.build/workspace%.bin: .build/workspace%.elf
	$(OBJCOPY) -O binary $< $@

.build/jwnix.rom: .build/boot/rom.o
	$(OBJCOPY) -O binary -j .text $< $@

.build/jwnix-option.rom: .build/boot/option.o
	$(OBJCOPY) -O binary -j .text $< $@.unsigned
	python3 -c 'import sys; rom = sys.stdin.buffer.read()[:-1]; sys.stdout.buffer.write(rom + bytes([-sum(rom) % 256]))' < $@.unsigned > $@

.build/efi.elf: boot/efi.ld .build/boot/efi.o $(workspace_efi)
	$(LD) --gc-sections -T $^ -o $@

$(efi): .build/efi.elf
	@mkdir -p $(@D)
	$(OBJCOPY) -O pei-x86-64 --subsystem=efi-app --file-alignment=512 \
		--section-alignment=4096 -j .text -j .data -j .reloc $< $@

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

smoke-workspace:
	QEMU="$(QEMU)" OVMF="$(OVMF)" bin/smoke --workspace bin/jwnix -- $(QEMUFLAGS)

clean:
	rm -rf .build jwnix.img

.PHONY: all install run run-lord run-seabios run-rom run-efi smoke smoke-workspace clean
-include $(objects:.o=.d) $(workspace16:.o=.d) $(workspace32:.o=.d) $(workspace_efi:.o=.d) \
    .build/boot/efi.d .build/boot/option.d .build/boot/rom.d
