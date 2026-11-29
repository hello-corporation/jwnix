#ifndef JWNIX_UNIX_H
#define JWNIX_UNIX_H

#include <types.h>

#define TASKS 8
#define FILE_BYTES 8192
#define NAME_BYTES 32
#define AOUT "JWNX"
#define AOUT_HEADER 4

enum { O_READ, O_WRITE, O_APPEND };

void unix_init(void *programs);
int open(const char *path, int mode);
void close(int fd);
int read(int fd, void *data, int count);
int write(int fd, const void *data, int count);
int pipe(int ends[2]);
int istty(int fd);
int readdir(int fd, char name[NAME_BYTES]);
int chdir(const char *path);
int mkdir(const char *path);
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
int makedir(int argc, char **argv);
int assemble(int argc, char **argv);
int compile(int argc, char **argv);

#endif
