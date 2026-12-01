#ifndef JWNIX_TASK_H
#define JWNIX_TASK_H

#include <unix.h>

#define FDS 12

struct file;
struct inode;

struct task {
    struct file *fd[FDS];
    struct inode *cwd;
    void *sp;
    u8 *code;
    int argc, state, status;
    char **argv;
    const char *exec_name;
    char path[PATH_BYTES];
    u64 stack[2048] __attribute__((aligned(16)));
};

extern struct task *current;

void task_init(void *programs);
int task_id(void);
void task_yield(void);
bool task_uses_cwd(const struct inode *node);
int spawn_path(const char *path, int argc, char **argv, int in, int out);
_Noreturn void task_exit(int status);
int exec_run(const char *path);

#endif
