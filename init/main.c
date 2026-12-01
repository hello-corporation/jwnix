#include <ramfs.h>
#include <task.h>
#include <tty.h>

void idt_init(void);
_Noreturn void kernel_trap(void);

int sh_main(int argc, char **argv);
int vi_main(int argc, char **argv);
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

static void rootfs(void)
{
    static const struct {
        const char *path;
        int (*entry)(int, char **);
    } commands[] = {
        { "/bin/sh",   sh_main },
        { "/bin/vi",   vi_main },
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
    terminal_init();
    idt_init();
    task_init();
    rootfs();

    char *rc[] = { "sh", "/etc/rc", 0 };
    run(rc);
    char *sh[] = { "sh", 0 };
    for (;;)
        run(sh);
}
