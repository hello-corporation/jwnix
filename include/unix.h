#ifndef JWNIX_UNIX_H
#define JWNIX_UNIX_H

#include <stdbool.h>
#include <stddef.h>
#include <syscall.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

#define TASKS 8
#define INODES 64
#define FILE_BYTES 8192
#define PATH_BYTES 2048
#define LINE_BYTES 512
#define ARGS 16
#define ARG_BYTES (LINE_BYTES + PATH_BYTES)
#define AOUT "JWNX"
#define AOUT_HEADER 4

int open(const char *path, int mode);
int close(int fd);
int read(int fd, void *data, int count);
int write(int fd, const void *data, int count);
int stat(const char *path, struct stat *info);
int fstat(int fd, struct stat *info);
int lseek(int fd, long offset, int whence);
int ftruncate(int fd, long length);
int pipe(int ends[2]);
int dup(int fd);
int dup2(int fd, int target);
int istty(int fd);
int ioctl(int fd, int request, void *arg);
int readdir(int fd, struct dirent *entry);
int getcwd(char *path, int size);
int chdir(const char *path);
int mkdir(const char *path);
int rmdir(const char *path);
int unlink(const char *path);
const char *getpath(void);
int setpath(const char *value);
bool nextpath(const char **next, char dir[PATH_BYTES]);

int spawn(char **argv, int in, int out);
int exec(const char *path, char **argv, int in, int out);
void cancel(int pid);
int wait(int pid);

int read_up_to(int fd, void *data, int count);
int print(int fd, const char *s);
int error(const char *name, const char *message);

#endif
