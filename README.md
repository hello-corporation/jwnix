# jwnix

A small x86-64 Unix you can boot in a terminal. It has a shell, a RAM
filesystem, pipes, vi, and a C compiler small enough to read. Programs
use `int 0x80` to open files, write to pipes, and replace themselves.

On x86-64 Linux, install with GNU Make, GCC, GNU binutils, and Python 3.
The launcher uses Bash and `qemu-system-x86_64`.

```sh
make install PREFIX="$HOME/.local"
jwnix --help
jwnix
```

At the `@` prompt, try making a program.

```sh
cd /tmp
echo 'int main() { puts("hello"); return 0; }' > hello.c
vi hello.c
cc hello.c
exec ./a.out
```

In `vi`, press `i` to edit, then Escape and `:wq` to save. When the
program returns, init starts a fresh shell. Type `shutdown` to exit QEMU.
In terminal mode, Ctrl-A then x exits at any stage. In GUI mode,
close the QEMU window.

## Choose a boot path

Put `~/.local/bin` on `PATH` for the user installation above. Bash with
`bash-completion` can pick up the installed completion. To load it
directly for the current shell, run
`source ~/.local/share/bash-completion/completions/jwnix`.
From a checkout, `bin/jwnix` builds the selected image and runs it.
`make run` also launches the default path.

| Command | First hello |
| --- | --- |
| `jwnix` | SeaBIOS hands off to the 16-bit BIOS disk boot sector. |
| `jwnix --option-rom hello` | SeaBIOS calls the jwnix option ROM before booting the disk. |
| `jwnix --firmware rom --boot embedded` | QEMU starts in a 64 KiB jwnix reset ROM. The ROM copies the kernel into RAM and starts it without a disk. |
| `jwnix --firmware ovmf --boot efi` | OVMF loads `BOOTX64.EFI`. Esc shuts down QEMU. Any other key returns to OVMF. |

The disk and reset ROM paths converge at the 16-bit kernel entry. Both
announce the transition into 32-bit protected mode, the 64-bit kernel,
init, `/etc/rc`, and the interactive shell.

Use `--display gui` to open the serial console in a GTK-enabled QEMU.
For EFI, supply `--ovmf /path/to/OVMF_CODE.fd` if the launcher cannot
find an x64 OVMF image. See `jwnix --help` for the boot graph and all
options.

## Open the TTY workspace

Enter `shaddai [PATH]` at the guest shell to browse a directory or edit a
file. Choose a startup point with `--workspace STAGE`.

```sh
jwnix --workspace protected
jwnix --option-rom hello --workspace all
jwnix --firmware rom --workspace all
jwnix --firmware ovmf --workspace efi
```

| Stage | Where it opens |
| --- | --- |
| `option` | SeaBIOS option ROM in real mode, with `--option-rom hello` |
| `boot` | BIOS disk boot sector in real mode |
| `reset` | jwnix reset ROM in real mode, with `--firmware rom` |
| `real` | 16-bit kernel entry |
| `protected` | 32-bit protected-mode kernel entry |
| `long` | 64-bit kernel after `/etc/rc` |
| `efi` | x64 UEFI application, with `--firmware ovmf` |
| `all` | Each stage on the selected path, in boot order |

Alt+1 opens Files, Alt+2 returns to the Vim-key Editor, and Alt+3 opens
Terminal in the Files directory. Use arrows or `j/k` to browse and Enter
to open an entry. F1 opens Help. Ctrl+D returns from Terminal. F10 or
Ctrl+Q resumes the boot, returns to the guest shell, or returns to OVMF
from EFI.

Before kernel init, Files contains `README` and a writable `notes` file
in RAM for the current session. Terminal offers commands such as `stage`,
`ls`, and `cat`. After init, Files and Editor work on the guest filesystem
and Terminal runs `/bin/sh`, including pipes and redirects.

The same C workspace, editor, and serial terminal sources are built for
16-bit real mode, 32-bit protected mode, the 64-bit kernel, and x64 UEFI.
Run `make smoke-workspace` with QEMU and OVMF to exercise the interface and
handoffs on all three boot paths.

## Ask a model

`jwnix --lord` uses Python 3 to connect COM2 to the host's `lord`
command. Use `LORD=/path/to/lord` to choose the executable. Provider
selection and authentication happen on the host.

```sh
echo 'Why does a pipe need an end-of-file?' | lord
```

## Boot a revision

Commit changes to the kernel or `etc/rc` as ordinary source changes.
From a source checkout, `bin/jwnix --rev HEAD^` builds and boots the
parent commit from a temporary Git archive. Files created inside jwnix
live in RAM until reboot.

## Read the source

`boot/boot.S` takes you from the first disk sector to `init/main.c`.
Follow an `exec` from `usr/sh.c` into `kernel/exec.c` or a pipe from
the shell into `fs/file.c`.

```sh
man -M "$PWD/usr/man" 7 jwnix
man -M "$PWD/usr/man" 2 syscall
make smoke
```
