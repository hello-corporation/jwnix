#include <ramfs.h>
#include <string.h>
#include <task.h>
#include <tty.h>

#define FILES 32
#define PIPE_BYTES 512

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

/* Descriptor copies share a file slot and its offset. */
static struct file files[FILES], tty;
static struct pipe pipes[TASKS - 1];

static struct file *fd_get(int fd)
{
    return fd >= 0 && fd < FDS ? current->fd[fd] : 0;
}

static int fd_install(struct file file)
{
    for (int fd = 0; fd < FDS; fd++) {
        if (fd_get(fd))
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
    bool cloexec = mode & O_CLOEXEC;
    mode &= ~O_CLOEXEC;
    if (mode < O_READ || mode > O_UPDATE)
        return -1;
    int fd = fd_install((struct file){ .mode = mode });
    if (fd < 0)
        return -1;

    enum lookup lookup = mode == O_WRITE || mode == O_APPEND ? CREATE_FILE : LOOKUP;
    struct inode *node = inode_lookup(path, lookup);
    if (!node || (mode != O_READ && (node->directory || node->command))) {
        close(fd);
        return -1;
    }
    fd_get(fd)->inode = node;
    node->opens++;
    if (mode == O_WRITE)
        node->size = 0;
    if (cloexec)
        current->close_on_exec |= 1u << fd;
    return fd;
}

int close(int fd)
{
    struct file *file = fd_get(fd);
    if (!file)
        return -1;
    current->fd[fd] = 0;
    current->close_on_exec &= ~(1u << fd);
    release(file);
    return 0;
}

int dup2(int fd, int target)
{
    struct file *file = fd_get(fd);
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
    if (!fd_get(fd))
        return -1;
    for (int target = 0; target < FDS; target++)
        if (!fd_get(target))
            return dup2(fd, target);
    return -1;
}

int fstat(int fd, struct stat *info)
{
    struct file *file = fd_get(fd);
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
    struct file *file = fd_get(fd);
    if (!file || !file->inode || inode_type(file->inode) != T_FILE)
        return -1;
    int base;
    switch (whence) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = file->pos;
        break;
    case SEEK_END:
        base = file->inode->size;
        break;
    default:
        return -1;
    }
    if (offset < -base || offset > FILE_BYTES - base)
        return -1;
    return file->pos = base + offset;
}

int ftruncate(int fd, long length)
{
    struct file *file = fd_get(fd);
    if (!file || !file->inode || file->mode == O_READ ||
        length < 0 || length > FILE_BYTES)
        return -1;
    struct inode *node = file->inode;
    for (int i = node->size; i < length; i++)
        node->data[i] = 0;
    node->size = length;
    return 0;
}

int readdir(int fd, struct dirent *entry)
{
    struct file *file = fd_get(fd);
    if (!entry || !file || !file->inode || !file->inode->directory)
        return -1;
    return inode_readdir(file->inode, &file->pos, entry);
}

int istty(int fd)
{
    return fd_get(fd) == &tty;
}

int ioctl(int fd, int request, void *arg)
{
    return istty(fd) ? terminal_ioctl(request, arg) : -1;
}

void files_init(void)
{
    tty.refs = 3;
    for (int fd = 0; fd < 3; fd++)
        current->fd[fd] = &tty;
}

int files_inherit(struct task *task, int in, int out)
{
    struct file *input = fd_get(in), *output = fd_get(out), *errors = fd_get(2);
    if (!input || !output || !errors)
        return -1;
    task->fd[0] = input;
    task->fd[1] = output;
    task->fd[2] = errors;
    input->refs++;
    output->refs++;
    errors->refs++;
    return 0;
}

void files_close(struct task *task)
{
    for (int fd = 0; fd < FDS; fd++) {
        release(task->fd[fd]);
        task->fd[fd] = 0;
    }
    task->close_on_exec = 0;
}

void files_exec(int in, int out)
{
    if (in != 0) {
        dup2(in, 0);
        close(in);
    }
    if (out != 1) {
        dup2(out, 1);
        close(out);
    }
    for (int fd = 0; fd < FDS; fd++)
        if (current->close_on_exec & (1u << fd))
            close(fd);
}

int pipe(int ends[2])
{
    if (!ends)
        return -1;
    for (int i = 0; i < TASKS - 1; i++) {
        struct pipe *p = &pipes[i];
        if (p->reader || p->writer)
            continue;
        ends[0] = fd_install((struct file){ .pipe = p, .mode = O_READ });
        if (ends[0] < 0)
            return -1;
        ends[1] = fd_install((struct file){ .pipe = p, .mode = O_WRITE });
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
    struct file *file = fd_get(fd);
    if (!file || count < 0 || (count && !data))
        return -1;
    if (!count)
        return 0;
    if (file == &tty)
        return terminal_read(data, count);
    if (file->mode != O_READ && file->mode != O_UPDATE)
        return -1;
    if (file->pipe) {
        struct pipe *p = file->pipe;
        while (p->tail == p->head && p->writer)
            task_yield();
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
    struct file *file = fd_get(fd);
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
                task_yield();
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
