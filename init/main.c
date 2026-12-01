#include <firmware.h>
#include <ramfs.h>
#include <task.h>
#include <tty.h>

void idt_init(void);
_Noreturn void kernel_trap(void);

int sh_main(int argc, char **argv);
int vi_main(int argc, char **argv);
int shaddai_main(int argc, char **argv);
int compile(int argc, char **argv);
int lord(int argc, char **argv);
int ls(int argc, char **argv);
int cat(int argc, char **argv);
int rm(int argc, char **argv);
int echo(int argc, char **argv);
int cd(int argc, char **argv);
int pwd(int argc, char **argv);
int makedir(int argc, char **argv);
int removedir(int argc, char **argv);
int clear(int argc, char **argv);

extern const char _binary_etc_rc_start[], _binary_etc_rc_end[];

static int shutdown(int argc, char **argv)
{
    if (argc != 1)
        return error(argv[0], "usage: shutdown");
    u8 device;
    asm volatile("inb $0xf4, %0" : "=a"(device));
    if (device != 0)
        return error(argv[0], "start QEMU with the jwnix launcher");
    terminal_writestring("jwnix: shutting down\r\n");
    asm volatile("outb %0, $0xf4" : : "a"((u8)0x10));
    for (;;)
        asm volatile("hlt");
}

static void rootfs(void)
{
    static const struct {
        const char *path;
        int (*entry)(int, char **);
    } commands[] = {
        { "/bin/sh",   sh_main },
        { "/bin/vi",   vi_main },
        { "/bin/shaddai", shaddai_main },
        { "/bin/cc",   compile },
        { "/bin/lord", lord },
        { "/bin/ls",   ls },
        { "/bin/cat",  cat },
        { "/bin/rm",   rm },
        { "/bin/echo", echo },
        { "/bin/cd",   cd },
        { "/bin/pwd",  pwd },
        { "/bin/mkdir", makedir },
        { "/bin/rmdir", removedir },
        { "/bin/clear", clear },
        { "/bin/shutdown", shutdown },
    };

    ramfs_init();
    files_init();
    setpath("/bin");
    mkdir("/bin");
    mkdir("/etc");
    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++)
        inode_lookup(commands[i].path, CREATE_FILE)->command = commands[i].entry;

    int fd = open("/etc/rc", O_WRITE);
    int size = _binary_etc_rc_end - _binary_etc_rc_start;
    if (write(fd, _binary_etc_rc_start, size) != size)
        kernel_trap();
    close(fd);
}

static void run(char **argv)
{
    int pid = spawn(argv, 0, 1);
    if (pid < 0)
        kernel_trap();
    wait(pid);
}

_Noreturn void start_kernel(void)
{
    terminal_init(task_yield);
    terminal_writestring("hello from the 64-bit kernel\r\n");
    idt_init();
    task_init();
    rootfs();

    terminal_writestring("jwnix: init is running /etc/rc\r\n");
    char *rc[] = { "sh", "/etc/rc", 0 };
    run(rc);
    if (workspace_requested("long")) {
        char *workspace[] = { "shaddai", 0 };
        run(workspace);
    }
    terminal_writestring("jwnix: interactive shell ready. Type shutdown to exit QEMU.\r\n");
    char *sh[] = { "sh", 0 };
    for (;;)
        run(sh);
}
