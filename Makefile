# hi there!

# welcome to the new academia

# one of our projects is building an os

# here's some background on a few things, in case you're new

##########################
###                    ###
###   Background! :D   ###
###                    ###
###        ||          ### || (in computing): "or"
###                    ###
### How makefiles w||k ###  w||k (new w||ld): work
### and why they're eu ###  eu: good in Akkademese
### for u for w/e u do ### 	w/e: what ever. u: you
### (apologies for the ###  apologies: unnecessary
### unnecessary greek, ###  unnecessary: apologies
### but this is the nu ###	nu (ν): n in Akkademia
### academia after all ###  academia (slang): ibid
### & academia does θ@ ###  θ  (theta): th in ibid
### sort of thiŋ ok so ###  ŋ  (eng): 	ng in ibid
###                    ###  ibid: same ... in ibid 
###     ... .. .       ###
###         .. .	   ### 	Akkademese (n) ancient
###            .  	   ###  language of Akkad, now
###     	    	   ###  dead, but still funny.
###     	. ..	   ###	
###     . .. ...       ###	This finishes the dict
###       .. ...       ###	At least the short one
###          ...       ###  About the old academia
###           ..       ###      .
###            .       ###      ..
##########################  Longer Dict begins now
###                         ... || ...
##                          ..  || ..             # 二 (er) two @ zh, sounds like "R"
#                           .    | .              # 一 (yi) one @ zh, sounds like "E"
#                           L      Ꞁ              # Ꞁ  (ד)  "D" @ הe hebrew alphabet
#							  L  Ꞁ                # ה  (he) the @ tה hebrew alphabet
#                              LꞀ                 # LꞀ (ld) the dynamic linker (us.)
#												  #         ... see also "ld" below.
#                                                 #         ... ok so!...
#                                                 #
#                                                 #
####################                              #
### Makefiles &c ###                              # &c: Abbrev iv "etc" in Old Akkad
####################                              #  k here we go 五 HI V 🖐️ eu good
#
#
# 				(Narrator: The Makefile clears its throat)
#
#
# you don't need this line, it's just here to show how make syntax works
.DEFAULT_GOAL: default

# ibid
.DELETE_ON_ERROR:

# make is great but it's also insane in some ways
# for example, it *keeps* the spaces before the #
# if you want to add a comment on some line, like
# we wanted to below, but those *break make*...so
# we have to do this# ugly thing that I'll do for
# a few lines before giving up and not doing that
# ...cuz ew

 # hardware
QEMU ?= qemu-system-x86_64# standard modern non-fruity laptop hardware (ew!...)
QOPT ?= $(QEMUFLAGS)# none for now (this is that ugly no spaces before #thing.)

# compiler! :^)
CC = cc

# assembler! :o :|
AS = nasm

# linker! :D
LD = ld

# exercise for the non-tired reader:
# find two ways to read the faces
# in those 3 comments as w||ds
# hint: ignoring punctuation
# hint: vertically kids!
# ... l||d gɔd eu f$@ŋ
# ... k兒s didn't l耳n
# ... 𒀭 一θŋ

OBJCOPY = objcopy# binary surgery
MKISOFS = mkisofs# bootable iso

# C PP
CPPFLAGS += -Iinclude -Ikernel -Idrivers
CFLAGS ?= -Oz -Wall -Wextra

# The OS
KERNEL_CFLAGS := -std=gnu11 -m64 -ffreestanding -fpie -mno-red-zone -fshort-wchar \
                 -mgeneral-regs-only -fno-stack-protector -fno-asynchronous-unwind-tables

# compiler's outputs,
# before ld links em.
OBJECTS := $(addprefix .build/,boot/entry64.o drivers/keyboard.o kernel/main.o \
           kernel/terminal.o kernel/framebuffer.o kernel/stdlib.o kernel/unix.o kernel/etc.o \
           usr/sh.o usr/cmd.o usr/vi.o usr/code.o usr/as.o usr/cc.o usr/lord.o usr/universe.o usr/make.o)

# old style firmware (bios)
BIOS_OBJECTS := .build/boot/boot.o .build/boot/bios.o $(OBJECTS)

# new style firmware (uefi)
EFI_OBJECTS := .build/boot/efi.o $(OBJECTS)

# make targets that aren't files
.PHONY: all iso qemu run clean smoke smoke-lord smoke-gen run-lord

# what happens when you just type 'make': it does whatever 'boot' is
default: boot

# boot is boot-iso
boot: boot-iso

# boot-iso does 'make iso' and then 'make run'
boot-iso: iso run

# boot-bin does 'make bin' and then make ibid
boot-bin: bin run

# the os can be built and run in two ways
# 1. there's a bin(ary) version for legacy MBR boot (&c) stuff &
# 2. there's 𒀭 iso(morphic, for most purposes) bootable cd thing
bin: jasonwnix
iso: jasonwnix.iso

# 𒀭 . An. 1. The Sumerian word for the highest god, in their pantheon.
#         2. A silent determinative referring to any deity in general.
#         3. The generic word in ibid for a generic god, pron. DINGIR.
#         0. An asterisk, with eu / dingir vibes: the primary thing we
#			 build and run with our Makefile's default make target 𒀭 .
#
# Sumer 𒀭 . The only city more ancient & badass than... well... Akkad.
#
# This completes the proof.
#
# QED
#
# Ok back to the new academia
#
# Here's how we compile the new academia
#
# Or at least the minimal bootable interface to it.
#
# It is beyond the scope of this operating system to make a
# more minimal bootable interface to the new academia, since, well,
# this os is this os.
#
# QED again.
#
# Ok here's the files.
#
# Hope you're an [object] phile where [object] equals file
# aka a file phile cuz here's the Makefile's 'make [file]'
# make targets that get separately compiled before finally
# being stitched all into one task that runs by (drumroll)
# ld! Sincerely, LD. Ok back to w||k ya f$@king $o-philes.

# TODO: explain the build
.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(KERNEL_CFLAGS) -MMD -MP -c $< -o $@

.build/%.o: %.asm
	@mkdir -p $(@D)
	$(AS) -f elf64 -MD $(@:.o=.d) -o $@ $<

.build/kernel/etc.o: etc/hostname etc/motd etc/path etc/worlds src/nsh/Makefile src/nsh/gen src/nsh/src/main.c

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

-include $(BIOS_OBJECTS:.o=.d) $(EFI_OBJECTS:.o=.d)
