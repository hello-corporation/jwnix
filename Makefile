.DELETE_ON_ERROR:

CC = cc
OBJCOPY = objcopy
QEMU = qemu-system-x86_64
CPPFLAGS += -Iinclude
CFLAGS ?= -Os -Wall -Wextra
KFLAGS = -ffreestanding -fno-pie -mno-red-zone -mgeneral-regs-only -fno-stack-protector

objects := $(addprefix .build/, boot/boot.o init/main.o init/rc.o \
    kernel/idt.o kernel/syscall.o kernel/task.o kernel/exec.o kernel/tty.o \
    fs/ramfs.o fs/file.o lib/string.o lib/io.o \
    usr/sh.o usr/vi.o usr/cc.o usr/cmd.o usr/lord.o)
vm = $(QEMU) -drive format=raw,file=jwnix.img -display none -nic none

all: jwnix.img

jwnix.img: .build/jwnix
	$(OBJCOPY) -O binary $< $@

.build/jwnix: boot/boot.ld $(objects)
	$(CC) -nostdlib -no-pie -Wl,--build-id=none,-z,noexecstack -T $< $(objects) -o $@

.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KFLAGS) -MMD -MP -c $< -o $@

.build/boot/boot.o: boot/boot.S
	@mkdir -p $(@D)
	$(CC) -c $< -o $@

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
run: jwnix.img
	$(vm) -serial mon:stdio $(QEMUFLAGS)

run-lord: jwnix.img
	bin/relay $(vm) -serial mon:stdio $(QEMUFLAGS)
endif

smoke: jwnix.img
	bin/smoke $(vm) -serial stdio -monitor none $(QEMUFLAGS)

clean:
	rm -rf .build jwnix.img

.PHONY: all run run-lord smoke clean
-include $(objects:.o=.d)
