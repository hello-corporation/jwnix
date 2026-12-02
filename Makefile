# Run make -pn to see the preprocessed Makefile

CC 	    = gcc
AS      = gas
ASM     = nasm
LD32    = ld -m elf_i386
INCLUDE = -I include
KERNEL_CFLAGS = -ffreestanding -Wall -Wextra -fno-stack-protector -mgeneral-regs-only $(INCLUDE)
CFLAGS  = -m32 -nostdlib -fno-pic $(KERNEL_CFLAGS)
SYSLOAD = 0x8000

# Make the build nice to look at
Q		= @
MSG		= echo -e "  (MSG)\t   "
ASMSG	= echo -e "  (ASM)\t   "
CCMSG	= echo -e "  (CC) \t   "

TARGET_ARCH	=
CPPFLAGS 	=
MAKEFLAGS  += --no-print-directory --warn-undefined-variables

# Note: entry32.asm has to be first, or else we need a linker script.
#
# Update: We have a linker script! I tried the first thing I could
# think of in a linker script and it magically worked somehow, with
# zero retries. I don't know if that's ever happened before for
# anything at this level. So we now use a linker script for the
# kernel, compile the bootloader and the kernel separately,
# fucking *cat them together* (lol), and then just execute the
# thing and it works because we hooked up the addresses right
# and we still haven't set up virtual memory yet so everything
# makes sense. Hallelujah!
obj :=


# include the description for each module
MODULES := 	kernel drivers
INCLUDE += 	$(patsubst %,-I %,$(MODULES))
include		$(patsubst %,%/Makefile,$(MODULES))

# Names of the targets we'll define later, to build each subdirectory
BUILDMODULES   = $(MODULES:%=build-%)

EFI_DIR = .build/efi
EFI_OBJECTS = $(addprefix $(EFI_DIR)/,boot/efi.o boot/entry64.o \
	kernel/framebuffer.o $(filter-out kernel/entry32.o,$(obj)))
EFI_CFLAGS = -m64 -Os -fpie -fshort-wchar -mno-red-zone \
	-fno-asynchronous-unwind-tables -fno-unwind-tables $(KERNEL_CFLAGS)


%.o: %.c Makefile
	$(Q)$(CCMSG)"$<"
	$(Q)$(CC) -c -o $@ $< $(CFLAGS)

%.o: %.asm
	$(Q)$(ASMSG)"$<"
	$(Q)$(ASM) -f elf32 -o $@ $<

all: syntax-examples bootloader jasonwnix

syntax-examples:
	$(Q)$(MSG)"Starting build in target $@. Get ready bitches!"
	$(Q)$(MSG)"INCLUDE = $(INCLUDE)"
	$(Q)$(MSG)"MODULES = "$(MODULES)
	$(Q)$(MSG)"BUILDMODULES = "$(patsubst %,build-%,$(MODULES))
	$(Q)$(MSG)$(filter drivers/%,$(obj))
	$(Q)$(MSG)$(foreach o,$(filter kernel/%,$(obj)),$$(basename $o))

bootloader: boot/boot.bin

boot/boot.bin: boot/boot.asm boot/gdt.asm boot/interrupt16.asm
	$(Q)$(ASMSG)boot/boot.asm
	$(Q)$(ASM) -f bin -o $@ $<

jasonwnix: boot/boot.bin $(BUILDMODULES) linker.ld
	$(Q)$(MSG)obj = $(obj)
	$(Q)$(MSG)"Linking object files"
	$(Q)$(LD32) -T linker.ld --oformat=binary -o kernel.bin $(obj)
	$(Q)$(MSG)"Making bootable image"
	$(Q)cat boot/boot.bin kernel.bin > jasonwnix

efi: jasonwnix-efi.img

$(EFI_DIR)/%.o: %.c Makefile
	$(Q)mkdir -p $(@D)
	$(Q)$(CC) $(EFI_CFLAGS) -MMD -MP -c $< -o $@

$(EFI_DIR)/%.o: %.asm
	$(Q)mkdir -p $(@D)
	$(Q)$(ASM) -f elf64 -MD $(@:.o=.d) -o $@ $<

$(EFI_DIR)/kernel.elf: boot/efi.ld $(EFI_OBJECTS)
	$(Q)$(LD) -m elf_x86_64 -pie --no-dynamic-linker -z noexecstack -z text -T $< -o $@ $(EFI_OBJECTS)

$(EFI_DIR)/BOOTX64.EFI: $(EFI_DIR)/kernel.elf
	$(Q)objcopy -O pei-x86-64 --subsystem efi-app --strip-all \
		-j .text -j .rodata -j .data -j .bss -j .reloc $< $@

jasonwnix-efi.img: $(EFI_DIR)/BOOTX64.EFI
	$(Q)mformat -C -f 1440 -i $@ ::
	$(Q)mmd -i $@ ::/EFI ::/EFI/BOOT
	$(Q)mcopy -i $@ $< ::/EFI/BOOT/

iso: jasonwnix.iso

jasonwnix.iso: jasonwnix-efi.img
	$(Q)mkisofs -quiet -eltorito-platform efi -b efi.img -no-emul-boot \
		-o $@ -graft-points efi.img=$<


# Here's where all the magic lives
# Each call to this with some argument "stuff" defines a target called 
# build-stuff whose dependencies are the set of all object files
# in $(obj) that start with stuff/. It may turn out that this fails when
# the .c filename itself contains the module name. If so, try this:
# build-$(1): $(shell echo $(obj) | grep -Eo $(1)"/[^ ]*")
define target-factory
build-$(1): $(filter $(1)/%,  $(obj))
	$(Q)$(MSG)"In target build-$(1)"
endef

# Like a boss!
# ============
$(foreach mod, $(MODULES), $(eval $(call target-factory,$(mod))))

# The less dynamic way
# $(eval $(call target-factory,kernel))
# $(eval $(call target-factory,drivers))

clean:
	$(Q)$(MSG)"Cleaning source tree"
	$(Q)find -type f -regextype egrep -regex \
		'.*\.(bin|o)' -exec rm '{}' ';'
	$(Q)rm -rf $(EFI_DIR)
	$(Q)rm -f jasonwnix-efi.img jasonwnix.iso

.PHONY: subdirs $(MODULES)
.PHONY: all clean bootloader efi iso $(BUILDMODULES)

.DELETE_ON_ERROR:
-include $(EFI_OBJECTS:.o=.d)
