#include <unix.h>
#include <workspace.h>

int shaddai_main(int argc, char **argv)
{
    if (argc > 2)
        return error("shaddai", "usage: shaddai [path]");
    return shaddai_workspace("x86-64 long mode", argc == 2 ? argv[1] : 0);
}

void workspace_shell(const char *stage)
{
    (void)stage;
    char *argv[] = { "/bin/sh", 0 };
    int pid = spawn(argv, 0, 1);
    if (pid < 0) {
        error("shaddai", "no room for shell. Press any key to return");
        ioctl(0, TTY_KEY, 0);
    } else {
        wait(pid);
    }
}
