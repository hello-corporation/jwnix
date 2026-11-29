#include <stdlib.h>
#include <terminal.h>
#include <unix.h>

#define INODES 32
#define FILES 32
#define FDS 12
#define PIPE_BYTES 512

enum { FREE, READY, DONE };

struct inode {
    struct inode *parent;
    char name[NAME_BYTES];
    bool directory;
    int size, opens;
    int (*command)(int, char **);
    u8 data[FILE_BYTES];
};

struct pipe {
    unsigned head, tail;
    bool reader, writer;
    u8 data[PIPE_BYTES];
};

struct file {
    struct inode *inode;
    struct pipe *pipe;
    int refs, mode, pos;
};

struct task {
    struct file *fd[FDS];
    struct inode *cwd;
    void *sp;
    int argc, state, status;
    char **argv;
    u64 stack[2048] __attribute__((aligned(16)));
};

static struct inode inodes[INODES], *bin;
static struct pipe pipes[TASKS - 1];
static struct file files[FILES], tty;
static struct task tasks[TASKS], *current;
static u8 *programs;

extern void switch_stack(void **from, void *to);

static void yield(void)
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

static struct inode *child(struct inode *dir, const char *name, size_t len)
{
    if (!len || len >= NAME_BYTES)
        return 0;
    for (int i = 1; i < INODES; i++) {
        struct inode *node = &inodes[i];
        if (node->parent == dir && strlen(node->name) == len && !memcmp(node->name, name, len))
            return node;
    }
    return 0;
}

static struct inode *lookup(const char *path, bool create, bool directory)
{
    struct inode *dir = *path == '/' ? inodes : current->cwd;
    if (!*path)
        return 0;
    for (;;) {
        while (*path == '/')
            path++;
        if (!*path || !dir->directory)
            return dir->directory ? dir : 0;

        const char *name = path;
        while (*path && *path != '/')
            path++;
        size_t len = path - name;
        while (*path == '/')
            path++;

        if (len == 1 && name[0] == '.')
            continue;
        if (len == 2 && name[0] == '.' && name[1] == '.') {
            dir = dir->parent;
            continue;
        }

        struct inode *node = child(dir, name, len);
        if (node) {
            if (!*path)
                return path[-1] == '/' && !node->directory ? 0 : node;
            dir = node;
            continue;
        }
        if (*path || !create || len >= NAME_BYTES || (path[-1] == '/' && !directory))
            return 0;
        for (int i = 1; i < INODES; i++) {
            node = &inodes[i];
            if (!node->name[0] && !node->opens) {
                node->parent = dir;
                node->directory = directory;
                node->command = 0;
                node->size = 0;
                memcpy(node->name, name, len);
                node->name[len] = 0;
                return node;
            }
        }
        return 0;
    }
}

static struct file *get(int fd)
{
    return fd >= 0 && fd < FDS ? current->fd[fd] : 0;
}

static int install(struct file file)
{
    for (int fd = 0; fd < FDS; fd++) {
        if (get(fd))
            continue;
        for (int n = 0; n < FILES; n++) {
            if (!files[n].refs) {
                files[n] = file;
                files[n].refs = 1;
                current->fd[fd] = &files[n];
                return fd;
            }
        }
        break;
    }
    return -1;
}

static void release(struct file *file)
{
    if (!file || --file->refs)
        return;
    if (file->inode)
        file->inode->opens--;
    if (file->pipe) {
        if (file->mode == O_READ)
            file->pipe->reader = false;
        else
            file->pipe->writer = false;
    }
}

int open(const char *path, int mode)
{
    struct inode *node = lookup(path, false, false);
    bool create = !node && mode != O_READ;
    if (create)
        node = lookup(path, true, false);
    if (!node || (mode != O_READ && (node->directory || node->command)))
        return -1;
    int fd = install((struct file){ .inode = node, .mode = mode });
    if (fd < 0) {
        if (create)
            node->name[0] = 0;
        return -1;
    }
    node->opens++;
    if (mode == O_WRITE)
        node->size = 0;
    return fd;
}

void close(int fd)
{
    struct file *file = get(fd);
    if (file) {
        current->fd[fd] = 0;
        release(file);
    }
}

int chdir(const char *path)
{
    struct inode *dir = lookup(path, false, false);
    if (!dir || !dir->directory)
        return -1;
    current->cwd = dir;
    return 0;
}

int mkdir(const char *path)
{
    if (lookup(path, false, false))
        return -1;
    return lookup(path, true, true) ? 0 : -1;
}

int unlink(const char *path)
{
    struct inode *node = lookup(path, false, false);
    if (!node || node->directory || node->command)
        return -1;
    node->name[0] = 0;
    return 0;
}

int readdir(int fd, char name[NAME_BYTES])
{
    struct file *file = get(fd);
    if (!file || !file->inode || !file->inode->directory)
        return -1;
    while (++file->pos < INODES) {
        struct inode *node = &inodes[file->pos];
        if (node->name[0] && node->parent == file->inode) {
            memcpy(name, node->name, NAME_BYTES);
            return 1;
        }
    }
    return 0;
}

int istty(int fd)
{
    return get(fd) == &tty;
}

static int tty_read(u8 *data, int count)
{
    static u8 line[512];
    static int end, pos;
    static bool eof;
    if (pos == end && !eof) {
        pos = end = 0;
        for (;;) {
            int c = terminal_getchar();
            if (!c) {
                yield();
                continue;
            }
            if (c == 4) {
                eof = true;
                break;
            }
            if (c == '\r' || c == '\n') {
                line[end++] = '\n';
                terminal_putchar('\n');
                break;
            }
            if ((c == '\b' || c == 127) && end) {
                end--;
                terminal_putchar('\b');
            } else if ((c == '\t' || (c >= ' ' && c <= '~')) && end < (int)sizeof line - 1) {
                line[end++] = c == '\t' ? ' ' : c;
                terminal_putchar(line[end - 1]);
            }
        }
    }
    if (count > end - pos)
        count = end - pos;
    if (!count)
        eof = false;
    memcpy(data, line + pos, count);
    pos += count;
    return count;
}

int pipe(int ends[2])
{
    for (int i = 0; i < TASKS - 1; i++) {
        struct pipe *p = &pipes[i];
        if (p->reader || p->writer)
            continue;
        ends[0] = install((struct file){ .pipe = p, .mode = O_READ });
        if (ends[0] < 0)
            return -1;
        ends[1] = install((struct file){ .pipe = p, .mode = O_WRITE });
        if (ends[1] < 0) {
            close(ends[0]);
            return -1;
        }
        p->head = p->tail = 0;
        p->reader = p->writer = true;
        return 0;
    }
    return -1;
}

int read(int fd, void *data, int count)
{
    struct file *file = get(fd);
    if (!file || count < 0)
        return -1;
    if (!count)
        return 0;
    if (file == &tty)
        return tty_read(data, count);
    if (file->mode != O_READ)
        return -1;
    if (file->pipe) {
        struct pipe *p = file->pipe;
        while (p->tail == p->head && p->writer)
            yield();
        int n = 0;
        while (n < count && p->tail != p->head)
            ((u8 *)data)[n++] = p->data[p->tail++ % PIPE_BYTES];
        return n;
    }
    struct inode *node = file->inode;
    if (node->directory || node->command)
        return -1;
    if (file->pos >= node->size)
        return 0;
    if (count > node->size - file->pos)
        count = node->size - file->pos;
    memcpy(data, node->data + file->pos, count);
    file->pos += count;
    return count;
}

int write(int fd, const void *data, int count)
{
    struct file *file = get(fd);
    const u8 *src = data;
    if (!file || count < 0)
        return -1;
    if (file == &tty) {
        for (int i = 0; i < count; i++)
            terminal_putchar(src[i]);
        return count;
    }
    if (file->mode == O_READ)
        return -1;
    if (file->pipe) {
        struct pipe *p = file->pipe;
        for (int i = 0; i < count; i++) {
            while (p->head - p->tail == PIPE_BYTES && p->reader)
                yield();
            if (!p->reader)
                return i ? i : -1;
            p->data[p->head++ % PIPE_BYTES] = src[i];
        }
        return count;
    }
    struct inode *node = file->inode;
    if (file->mode == O_APPEND)
        file->pos = node->size;
    if (count > FILE_BYTES - file->pos)
        return -1;
    memcpy(node->data + file->pos, src, count);
    file->pos += count;
    if (file->pos > node->size)
        node->size = file->pos;
    return count;
}

static int exec(int argc, char **argv)
{
    struct inode *node = lookup(argv[0], false, false);
    if (!node)
        node = child(bin, argv[0], strlen(argv[0]));
    if (!node)
        return error(argv[0], "not found");
    if (node->command)
        return node->command(argc, argv);
    if (node->size <= AOUT_HEADER || memcmp(node->data, AOUT, AOUT_HEADER))
        return error(argv[0], "cannot execute");

    u8 *code = programs + (current - tasks) * FILE_BYTES;
    memcpy(code, node->data + AOUT_HEADER, node->size - AOUT_HEADER);
    return ((int (*)(int, char **))code)(argc, argv);
}

static _Noreturn void task_exit(int status)
{
    for (int fd = 0; fd < FDS; fd++)
        close(fd);
    current->status = status;
    current->state = DONE;
    for (;;)
        yield();
}

static _Noreturn void task_start(void)
{
    task_exit(exec(current->argc, current->argv));
}

int spawn(int argc, char **argv, int in, int out)
{
    struct file *input = get(in), *output = get(out), *errors = get(2);
    if (!input || !output || !errors)
        return -1;
    for (int pid = 1; pid < TASKS; pid++) {
        struct task *task = &tasks[pid];
        if (task->state != FREE)
            continue;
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
        task->fd[0] = input;
        task->fd[1] = output;
        task->fd[2] = errors;
        input->refs++;
        output->refs++;
        errors->refs++;
        return pid;
    }
    return -1;
}

/* The shell may discard a pipeline before its first yield. */
void cancel(int pid)
{
    struct task *task = &tasks[pid];
    for (int fd = 0; fd < 3; fd++) {
        release(task->fd[fd]);
        task->fd[fd] = 0;
    }
    task->state = FREE;
}

int wait(int pid)
{
    struct task *task = &tasks[pid];
    while (task->state != DONE)
        yield();
    task->state = FREE;
    return task->status;
}

long system_call(u32 call, int fd, void *data, int count)
{
    switch (call) {
    case 0: return read(fd, data, count);
    case 1: return write(fd, data, count);
    case 60: task_exit(fd);
    default: return -1;
    }
}

static void command(const char *path, int (*run)(int, char **))
{
    lookup(path, true, false)->command = run;
}

void unix_init(void *code)
{
    programs = code;
    current = tasks;
    inodes[0].parent = inodes;
    inodes[0].directory = true;
    current->cwd = inodes;
    current->state = READY;
    tty.refs = 3;
    for (int fd = 0; fd < 3; fd++)
        current->fd[fd] = &tty;
    bin = lookup("/bin", true, true);
    mkdir("/tmp");
    command("/bin/sh", sh_main);
    command("/bin/ls", ls);
    command("/bin/cat", cat);
    command("/bin/rm", rm);
    command("/bin/echo", echo);
    command("/bin/cd", cd);
    command("/bin/mkdir", makedir);
    command("/bin/as", assemble);
    command("/bin/cc", compile);
}
