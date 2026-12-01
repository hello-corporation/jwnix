#include <commands.h>
#include <task.h>
#include <terminal.h>

void idt_init(void);
void rootfs_init(void);

_Noreturn void start_kernel(void *programs, bool graphics)
{
    terminal_init(graphics);
    idt_init();
    task_init(programs);
    rootfs_init();

    char *motd[] = { "cat", "/etc/motd", 0 };
    cat(2, motd);
    char *argv[] = { "sh", 0 };
    for (;;) {
        sh_load_path();
        if (command_at("/bin", "sh"))
            exec_path("/bin/sh", 1, argv);
        else
            sh_main(1, argv);
    }
}
