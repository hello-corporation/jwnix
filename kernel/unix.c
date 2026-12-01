#include <string.h>
#include <terminal.h>
#include <unix.h>

#define FILES 32
#define FDS 12
#define PIPE_BYTES 512

_Static_assert(PATH_BYTES >= (INODES - 1) * NAME_BYTES + 1, "cwd paths must fit");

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
    const char *exec_name;
    char path[PATH_BYTES];
    u64 stack[2048] __attribute__((aligned(16)));
};

static struct inode inodes[INODES];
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
    if (!path || !*path)
        return 0;
    struct inode *dir = *path == '/' ? inodes : current->cwd;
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
    if (mode < O_READ || mode > O_UPDATE)
        return -1;
    struct inode *node = lookup(path, false, false);
    bool create = !node && (mode == O_WRITE || mode == O_APPEND);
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

int close(int fd)
{
    struct file *file = get(fd);
    if (!file)
        return -1;
    current->fd[fd] = 0;
    release(file);
    return 0;
}

int dup2(int fd, int target)
{
    struct file *file = get(fd);
    if (!file || target < 0 || target >= FDS)
        return -1;
    if (fd != target) {
        file->refs++;
        close(target);
        current->fd[target] = file;
    }
    return target;
}

int dup(int fd)
{
    if (!get(fd))
        return -1;
    for (int target = 0; target < FDS; target++)
        if (!get(target))
            return dup2(fd, target);
    return -1;
}

static int inode_type(const struct inode *node)
{
    if (node->directory)
        return T_DIRECTORY;
    return node->command ? T_COMMAND : T_FILE;
}

int stat(const char *path, struct stat *info)
{
    struct inode *node = lookup(path, false, false);
    if (!node || !info)
        return -1;
    *info = (struct stat){ inode_type(node), node->size };
    return 0;
}

int fstat(int fd, struct stat *info)
{
    struct file *file = get(fd);
    if (!file || !info)
        return -1;
    if (file->inode)
        *info = (struct stat){ inode_type(file->inode), file->inode->size };
    else
        *info = (struct stat){ file == &tty ? T_TTY : T_PIPE, 0 };
    return 0;
}

int lseek(int fd, long offset, int whence)
{
    struct file *file = get(fd);
    if (!file || !file->inode || inode_type(file->inode) != T_FILE)
        return -1;
    int base;
    switch (whence) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = file->pos; break;
    case SEEK_END: base = file->inode->size; break;
    default: return -1;
    }
    if (offset < -base || offset > FILE_BYTES - base)
        return -1;
    return file->pos = base + offset;
}

int ftruncate(int fd, long length)
{
    struct file *file = get(fd);
    if (!file || !file->inode || file->mode == O_READ ||
        length < 0 || length > FILE_BYTES)
        return -1;
    struct inode *node = file->inode;
    for (int i = node->size; i < length; i++)
        node->data[i] = 0;
    node->size = length;
    return 0;
}

int getcwd(char *path, int size)
{
    int len = 0;
    for (struct inode *dir = current->cwd; dir != inodes; dir = dir->parent)
        len += strlen(dir->name) + 1;
    if (!len)
        len = 1;
    if (!path || size <= len)
        return -1;

    int end = len;
    path[end] = 0;
    path[0] = '/';
    for (struct inode *dir = current->cwd; dir != inodes; dir = dir->parent) {
        int n = strlen(dir->name);
        end -= n;
        memcpy(path + end, dir->name, n);
        path[--end] = '/';
    }
    return len + 1;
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

int rmdir(const char *path)
{
    struct inode *node = lookup(path, false, false);
    if (!node || node == inodes || !node->directory || node->opens)
        return -1;
    for (int i = 0; i < TASKS; i++)
        if (tasks[i].state == READY && tasks[i].cwd == node)
            return -1;
    for (int i = 1; i < INODES; i++)
        if (inodes[i].parent == node && inodes[i].name[0])
            return -1;
    node->name[0] = 0;
    return 0;
}

int unlink(const char *path)
{
    struct inode *node = lookup(path, false, false);
    if (!node || node->directory || node->command)
        return -1;
    node->name[0] = 0;
    return 0;
}

int readdir(int fd, struct dirent *entry)
{
    struct file *file = get(fd);
    if (!entry || !file || !file->inode || !file->inode->directory)
        return -1;
    while (file->pos < INODES) {
        struct inode *node = &inodes[file->pos++];
        if (node->name[0] && node->parent == file->inode) {
            memcpy(entry->name, node->name, strlen(node->name) + 1);
            entry->type = inode_type(node);
            return 1;
        }
    }
    return 0;
}

int istty(int fd)
{
    return get(fd) == &tty;
}

static int tty_key(void)
{
    int c;
    while (!(c = terminal_getchar()))
        yield();
    return c;
}

int ioctl(int fd, int request, void *arg)
{
    if (!istty(fd))
        return -1;
    switch (request) {
    case TTY_KEY:
        return tty_key();
    case TTY_SIZE:
        if (!arg)
            return -1;
        *(struct tty_size *)arg = (struct tty_size){ TTY_ROWS, TTY_COLS };
        return 0;
    case TTY_MOVE: {
        const struct tty_cursor *cursor = arg;
        if (!cursor || (unsigned)cursor->row >= TTY_ROWS || (unsigned)cursor->col >= TTY_COLS)
            return -1;
        terminal_move(cursor->row, cursor->col);
        return 0;
    }
    case TTY_ERASE:
        terminal_erase();
        return 0;
    case TTY_CLEAR:
        terminal_clear();
        return 0;
    default:
        return -1;
    }
}

static int tty_read(u8 *data, int count)
{
    static u8 line[512];
    static int end, pos;
    static bool eof;
    if (pos == end && !eof) {
        pos = end = 0;
        for (;;) {
            int c = tty_key();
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
    if (!ends)
        return -1;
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
    if (!file || count < 0 || (count && !data))
        return -1;
    if (!count)
        return 0;
    if (file == &tty)
        return tty_read(data, count);
    if (file->mode != O_READ && file->mode != O_UPDATE)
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
    if (!file || count < 0 || (count && !data))
        return -1;
    if (file == &tty) {
        for (int i = 0; i < count; i++)
            terminal_putchar(src[i]);
        return count;
    }
    if (file->mode == O_READ)
        return -1;
    if (!count)
        return 0;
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
    for (int i = node->size; i < file->pos; i++)
        node->data[i] = 0;
    memcpy(node->data + file->pos, src, count);
    file->pos += count;
    if (file->pos > node->size)
        node->size = file->pos;
    return count;
}

const char *getpath(void)
{
    return current->path;
}

int setpath(const char *value)
{
    size_t len = strlen(value);
    if (len >= sizeof current->path)
        return -1;
    memcpy(current->path, value, len + 1);
    return 0;
}

bool nextpath(const char **next, char dir[PATH_BYTES])
{
    if (!*next)
        return false;
    const char *start = *next, *end = start;
    while (*end && *end != ':')
        end++;
    size_t len = end - start;
    if (len)
        memcpy(dir, start, len);
    else
        dir[len++] = '.';
    dir[len] = 0;
    *next = *end ? end + 1 : 0;
    return true;
}

static bool executable(const struct inode *node)
{
    return node && !node->directory &&
           (node->command || (node->size > AOUT_HEADER &&
                              !memcmp(node->data, AOUT, AOUT_HEADER)));
}

static struct inode *command_node(const char *dir, const char *name)
{
    struct inode *parent = lookup(dir, false, false);
    return parent && parent->directory ? child(parent, name, strlen(name)) : 0;
}

bool command_at(const char *dir, const char *name)
{
    return executable(command_node(dir, name));
}

static struct inode *find_command(const char *name, bool *found)
{
    struct inode *node = 0;
    *found = false;
    if (!name || !*name)
        return 0;
    const char *end = name;
    while (*end && *end != '/')
        end++;
    if (*end) {
        node = lookup(name, false, false);
        *found = node != 0;
    } else {
        char dir[PATH_BYTES];
        const char *next = getpath();
        while (nextpath(&next, dir)) {
            node = command_node(dir, name);
            *found |= node != 0;
            if (executable(node))
                break;
        }
    }
    return executable(node) ? node : 0;
}

int exec_path(const char *path, int argc, char **argv)
{
    bool found;
    struct inode *node = find_command(path, &found);
    if (!node)
        return error(path, found ? "cannot execute" : "not found");
    if (node->command)
        return node->command(argc, argv);

    current->argc = argc;
    current->argv = argv;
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
    task_exit(exec_path(current->exec_name, current->argc, current->argv));
}

static int spawn_path(const char *path, int argc, char **argv, int in, int out)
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
        task->exec_name = path;
        memcpy(task->path, current->path, strlen(current->path) + 1);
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

int spawn(int argc, char **argv, int in, int out)
{
    return spawn_path(argv[0], argc, argv, in, out);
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

static int run(const char *path)
{
    bool found;
    struct inode *node = find_command(path, &found);
    if (!node)
        return error(path ? path : "run", found ? "cannot execute" : "not found");
    if (node->command)
        return node->command(current->argc, current->argv);
    /* A native child needs a separate image while its caller waits. */
    int pid = spawn_path(path, current->argc, current->argv, 0, 1);
    if (pid < 0)
        return error(path, "no room for task");
    return wait(pid);
}

long system_call(u32 call, long a, long b, long c)
{
    switch (call) {
    case SYS_READ: return read(a, (void *)b, c);
    case SYS_WRITE: return write(a, (const void *)b, c);
    case SYS_OPEN: return open((const char *)a, b);
    case SYS_CLOSE: return close(a);
    case SYS_STAT: return stat((const char *)a, (struct stat *)b);
    case SYS_FSTAT: return fstat(a, (struct stat *)b);
    case SYS_LSEEK: return lseek(a, b, c);
    case SYS_IOCTL: return ioctl(a, b, (void *)c);
    case SYS_PIPE: return pipe((int *)a);
    case SYS_DUP: return dup(a);
    case SYS_DUP2: return dup2(a, b);
    case SYS_GETPID: return current - tasks;
    case SYS_RUN: return run((const char *)a);
    case SYS_EXIT: task_exit(a);
    case SYS_FTRUNCATE: return ftruncate(a, b);
    case SYS_READDIR: return readdir(a, (struct dirent *)b);
    case SYS_GETCWD: return getcwd((char *)a, b);
    case SYS_CHDIR: return chdir((const char *)a);
    case SYS_MKDIR: return mkdir((const char *)a);
    case SYS_RMDIR: return rmdir((const char *)a);
    case SYS_UNLINK: return unlink((const char *)a);
    default: return -1;
    }
}

static void command(const char *path, int (*run)(int, char **))
{
    lookup(path, true, false)->command = run;
}

extern const char etc_hostname[], etc_motd[], etc_path[], etc_worlds[], nsh_source[];
extern const char nsh_makefile[], nsh_gen[];

static void seed_file(const char *path, const char *contents)
{
    int fd = open(path, O_WRITE);
    if (fd >= 0) {
        write(fd, contents, strlen(contents));
        close(fd);
    }
}

void unix_init(void *code)
{
    programs = code;
    current = tasks;
    inodes[0].parent = inodes;
    inodes[0].directory = true;
    current->cwd = inodes;
    current->state = READY;
    setpath("/bin");
    tty.refs = 3;
    for (int fd = 0; fd < 3; fd++)
        current->fd[fd] = &tty;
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
    seed_file("/etc/hostname", etc_hostname);
    seed_file("/etc/motd", etc_motd);
    seed_file("/etc/path", etc_path);
    seed_file("/etc/worlds", etc_worlds);
    seed_file("/src/nsh/src/main.c", nsh_source);
    seed_file("/src/nsh/Makefile", nsh_makefile);
    seed_file("/src/nsh/gen", nsh_gen);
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
