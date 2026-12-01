#include <task.h>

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
    case SYS_GETPID: return task_id();
    case SYS_EXEC: return exec((const char *)a, (char **)b, 0, 1);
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
