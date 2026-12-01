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
    unsigned close_on_exec;
    int state, status, argc;
    int (*entry)(int, char **);
    char **argv;
    char *arg_vector[ARGS + 1];
    char args[ARG_BYTES];
    char path[PATH_BYTES];
    u8 code[FILE_BYTES];
    u64 stack[2048] __attribute__((aligned(16)));
};

extern struct task *current;

void task_init(void);
int task_id(void);
void task_yield(void);
bool task_uses_cwd(const struct inode *node);
_Noreturn void task_exit(int status);

void files_init(void);
int files_inherit(struct task *task, int in, int out);
void files_close(struct task *task);
void files_exec(int in, int out);

#endif
