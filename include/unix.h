#ifndef JWNIX_UNIX_H
#define JWNIX_UNIX_H

#include <syscall.h>
#include <types.h>

#define TASKS 8
#define FILE_BYTES 8192
#define PATH_BYTES 2048
#define AOUT "JWNX"
#define AOUT_HEADER 4

void unix_init(void *programs);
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

int spawn(int argc, char **argv, int in, int out);
void cancel(int pid);
int wait(int pid);

int print(int fd, const char *s);
int error(const char *name, const char *message);
int sh_main(int argc, char **argv);
int ls(int argc, char **argv);
int cat(int argc, char **argv);
int rm(int argc, char **argv);
int echo(int argc, char **argv);
int cd(int argc, char **argv);
int pwd(int argc, char **argv);
int makedir(int argc, char **argv);
int removedir(int argc, char **argv);
int hostname(int argc, char **argv);
int clear(int argc, char **argv);
int vi_main(int argc, char **argv);
int assemble(int argc, char **argv);
int compile(int argc, char **argv);

#endif
