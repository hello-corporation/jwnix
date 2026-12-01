#include <commands.h>
#include <ramfs.h>
#include <string.h>

extern const char rootfs_files[];

static void seed_files(void)
{
    for (const char *path = rootfs_files; *path;) {
        const char *data = path + strlen(path) + 1;
        u32 size;
        memcpy(&size, data, sizeof size);
        data += sizeof size;

        int fd = open(path, O_WRITE);
        if (fd >= 0) {
            write(fd, data, size);
            close(fd);
        }
        path = data + size;
    }
}

static void command(const char *path, int (*run)(int, char **))
{
    inode_lookup(path, CREATE_FILE)->command = run;
}

void rootfs_init(void)
{
    ramfs_init();
    files_init();
    setpath("/bin");

    mkdir("/bin");
    mkdir("/tmp");
    mkdir("/etc");
    mkdir("/lib");
    mkdir("/lib/sh");
    mkdir("/src");
    mkdir("/src/nsh");
    mkdir("/src/nsh/src");
    mkdir("/src/nsh/dst");
    mkdir("/src/nsh/dst/bin");
    seed_files();

    command("/lib/sh/core", sh_main);
    command("/bin/ls", ls);
    command("/bin/cat", cat);
    command("/bin/rm", rm);
    command("/bin/echo", echo);
    command("/bin/cd", cd);
    command("/bin/pwd", pwd);
    command("/bin/mkdir", makedir);
    command("/bin/rmdir", removedir);
    command("/bin/hostname", hostname);
    command("/bin/clear", clear);
    command("/bin/vi", vi_main);
    command("/bin/as", assemble);
    command("/bin/cc", compile);
    command("/bin/lord", lord);
    command("/bin/universe", universe);
    command("/bin/world", universe);
    command("/bin/place", universe);
    command("/bin/name", universe);
    command("/bin/make", make_main);

    compile_file("/src/nsh/src/main.c", "/bin/sh");
}
