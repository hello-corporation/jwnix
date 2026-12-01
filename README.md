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

## Build and boot

On x86-64 Linux, install GNU Make, GCC with `-Oz` support, GNU binutils, NASM,
and QEMU.
Install mtools and `cdrtools` for `make iso`. The ISO build uses `mkisofs` from `cdrtools`.
Set `MKISOFS` to the executable path if it lives outside `PATH`.

```sh
make qemu   # build and boot the floppy
make iso    # build jasonwnix.iso
make run    # boot the ISO in QEMU
```

`make` builds the `jasonwnix` floppy image. `QEMU` selects the emulator and
`QEMUFLAGS` passes it extra arguments. For a terminal session, use
`make qemu QEMUFLAGS=-nographic` and press Ctrl-A then X to leave QEMU.

`jasonwnix.iso` boots from CD/DVD or a USB stick written in raw image mode.
Both BIOS and 64-bit UEFI start the same kernel. UEFI needs Secure Boot
disabled and a 32-bit RGB or BGR GOP framebuffer of at least 640×400.
The console accepts a PS/2 keyboard or COM1 at 115200 baud.

### Portability checks

`make smoke` boots a fresh ISO with the console on COM1. It checks shell
editing and completion, startup path and ordered world lookup. It also
changes the C launcher in `/src/nsh/src/main.c`, uses guest `cc` and
`make install` to replace `/bin/sh`, and starts the replacement.

`make smoke-lord` adds an opt-in COM2 relay and sends a real prompt to the
host's `lord`. `make run-lord` opens the same setup interactively. Set
`LORD=/path/to/lord` to pick the host executable. From the guest, use
`echo "Reply with hello" | lord`. The host executable receives one text
prompt on stdin with `--permission text`, and guest stdout, stderr and
exit status come from that invocation. Provider authentication stays
on the host. `make smoke-gen` also edits `gen` inside the guest, runs
`make src` with a live prompt, compiles the resulting C, and installs it.
The smoke and relay targets use Python 3 on the host.

The console shell launcher calls the kernel-linked parser at
`/lib/sh/core`. The standalone ISO boots from a RAM filesystem, so
guest installs and configuration edits last until reboot. Persistent
authentication and a guest-owned provider connection are still open.

## At the `@` prompt

```sh
cd /tmp
echo hello > letter
echo again >> letter
cat < letter | cat
ls
rm letter
```

Run `sh file` to read a script or `sh -c 'echo hello | cat'` to run a command.
Use Ctrl-D to finish typing into `cat` or leave a nested `sh`. Commands may
use `<`, `>`, or `>>` anywhere in a pipeline. Both `|` and `^` make a pipe.

Press Tab to complete command names and paths. When several names match,
Tab extends their common prefix or lists the matches. After `cd`, it
completes directory names. Use `./` to complete a local program by path.
Ctrl-L clears the screen and redraws the line.

The console shell reads `/etc/path` on startup. The file holds one absolute
directory per line in lookup order. Try `PATH=/tmp/bin:$PATH` to add a
directory to the current shell, or edit `/etc/path` and press Ctrl-D at the
prompt to start a fresh console shell.

`/etc/worlds` holds ordered prefixes. `world` shows the list,
`universe etc/hello` lists all matching paths in that order,
`name hello` looks across kinds, and `place / nsh` prints `/src/nsh`.

Use `pwd` to print your current directory, `mkdir` and `rmdir` to manage
directories, and `clear` to clear the console. `/etc/motd` is printed at
boot, and `hostname` reads `/etc/hostname`. Both files can be edited during
the session. Rebooting restores the copies from the boot image.

The shell adapts the early Toybox command loop and parser to jwnix's task
and file tables, with the `@` prompt of early Unix.
[Toybox source](https://github.com/landley/toybox/blob/39678e981ab1328ea2c47705623c50dad23369b7/toys/pending/sh.c)

## Edit a file with `vi`

Run `vi /tmp/notes`, press `i`, and type. Press Escape to return to Normal
mode, then type `:wq` and press Enter to save and quit.

- Move with the arrow keys or `h`, `j`, `k`, and `l`. Use `0` and `$` for the
  start and end of a line, and `gg` and `G` for the first and last lines.
- Use `i` or `a` to insert before or after the cursor, `I` or `A` to insert at
  either end of a line, and `o` or `O` to open a line below or above. Use `x`
  to delete a character and `dd` to delete a line.
- Use `:w` to save, `:w file` to save under a new name, `:q` to quit, or `:q!`
  to discard edits. You can start `vi` without a filename and name the file
  with `:w file`.

## Make an `a.out`

```sh
echo 'int main() { puts("hello from C"); return 0; }' > hello.c
cc hello.c
./a.out
```

`cc` accepts one `int main` with local integers, assignments, `+`, `-`, `*`,
parentheses, `return`, `puts` and `run` with string literals, and `putchar`.
`run` passes along the caller's arguments and standard streams and returns
the program's exit status.

Enter `cat > hello.s`, type these lines, then press Ctrl-D on an empty line.

```asm
mov eax, 1
mov edi, 1
lea rsi, message
mov edx, 14
int 0x80
xor eax, eax
ret
message: db "hello from as\n"
```

```sh
as -o hello hello.s
./hello | cat
```

`as` understands labels, `db`, the eight original registers in their 32-bit
and 64-bit forms, `mov`, `lea reg, label`, `add`, `sub`, `xor`, `cmp`,
`push`, `pop`, `jmp`, `jz`, `jnz`, `call`, `int`, `ret`, and `nop`.
Both tools accept `-o file` and use `-` to read source from standard input.

An executable starts with `JWNX` followed by position-independent x86-64
code. Entry and return follow the System V AMD64 calling convention.

## System calls

`int 0x80` takes the call number in `eax` and arguments in `rdi`, `rsi`,
and `rdx`. It returns in `rax` and preserves the other general-purpose
registers. Failed calls return `-1`. The constants and data structures are
in [include/syscall.h](include/syscall.h).

| Number | Call and arguments | Result on success |
| --- | --- | --- |
| 0 | `read(fd, buffer, count)` | Bytes read, or `0` at EOF |
| 1 | `write(fd, buffer, count)` | Bytes written |
| 2 | `open(path, mode)` | File descriptor |
| 3 | `close(fd)` | `0` |
| 4 | `stat(path, info)` | `0`, fills `struct stat` |
| 5 | `fstat(fd, info)` | `0`, fills `struct stat` |
| 8 | `lseek(fd, offset, whence)` | New byte offset |
| 16 | `ioctl(fd, request, arg)` | Key code for `TTY_KEY`, `0` for other TTY requests |
| 22 | `pipe(ends)` | `0`, fills the read and write descriptors |
| 32 | `dup(fd)` | New descriptor sharing the file offset |
| 33 | `dup2(fd, target)` | `target`, now sharing the file offset |
| 39 | `getpid()` | Task ID |
| 59 | `run(path)` | Exit status, with the caller's arguments and standard streams |
| 60 | `exit(status)` | Ends the task |
| 77 | `ftruncate(fd, length)` | `0`, resizes a writable file |
| 78 | `readdir(fd, entry)` | `1` and fills `struct dirent`, or `0` at end of directory |
| 79 | `getcwd(buffer, size)` | Path length including the terminating NUL |
| 80 | `chdir(path)` | `0` |
| 83 | `mkdir(path)` | `0` |
| 84 | `rmdir(path)` | `0` |
| 87 | `unlink(path)` | `0` |

`O_READ` opens an existing file for reading. `O_WRITE` creates or truncates
a file. `O_APPEND` creates a file if needed and writes at its end. `O_UPDATE`
opens an existing file for reading and writing at its current offset, which
starts at zero. `lseek` accepts `SEEK_SET`, `SEEK_CUR`, and `SEEK_END`.
`ftruncate` zero-fills any extension and preserves the descriptor's offset.

The file table and blocking ring-buffer pipes take after Linux 0.01. Eight
tasks share one address space and switch stacks when they wait. Files are
limited to 8 KiB each and live in RAM until reboot.
