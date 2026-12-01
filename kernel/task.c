#include <ramfs.h>
#include <string.h>
#include <task.h>

enum { FREE, READY, DONE };

static struct task tasks[TASKS];
struct task *current;

extern void switch_stack(void **from, void *to);

void task_init(void *programs)
{
    for (int i = 0; i < TASKS; i++)
        tasks[i].code = (u8 *)programs + i * FILE_BYTES;
    current = tasks;
    current->state = READY;
}

int task_id(void)
{
    return current - tasks;
}

bool task_uses_cwd(const struct inode *node)
{
    for (int i = 0; i < TASKS; i++)
        if (tasks[i].state == READY && tasks[i].cwd == node)
            return true;
    return false;
}

void task_yield(void)
{
    int first = current - tasks;
    for (int i = 1; i < TASKS; i++) {
        struct task *next = &tasks[(first + i) % TASKS];
        if (next->state == READY) {
            struct task *prev = current;
            current = next;
            switch_stack(&prev->sp, next->sp);
            return;
        }
    }
    asm volatile("pause");
}

_Noreturn void task_exit(int status)
{
    files_close(current);
    current->status = status;
    current->state = DONE;
    for (;;)
        task_yield();
}

static _Noreturn void task_start(void)
{
    task_exit(exec_path(current->exec_name, current->argc, current->argv));
}

int spawn_path(const char *path, int argc, char **argv, int in, int out)
{
    for (int pid = 1; pid < TASKS; pid++) {
        struct task *task = &tasks[pid];
        if (task->state != FREE)
            continue;
        if (files_inherit(task, in, out) < 0)
            return -1;
        /* Six saved registers, then the return address and ABI stack alignment. */
        u64 *sp = task->stack + sizeof task->stack / sizeof task->stack[0] - 8;
        for (int i = 0; i < 6; i++)
            sp[i] = 0;
        sp[6] = (u64)task_start;
        task->sp = sp;
        task->state = READY;
        task->cwd = current->cwd;
        task->argc = argc;
        task->argv = argv;
        task->exec_name = path;
        memcpy(task->path, current->path, strlen(current->path) + 1);
        return pid;
    }
    return -1;
}

int spawn(int argc, char **argv, int in, int out)
{
    return spawn_path(argv[0], argc, argv, in, out);
}

/* The shell may discard a pipeline before its first yield. */
void cancel(int pid)
{
    files_close(&tasks[pid]);
    tasks[pid].state = FREE;
}

int wait(int pid)
{
    struct task *task = &tasks[pid];
    while (task->state != DONE)
        task_yield();
    task->state = FREE;
    return task->status;
}
