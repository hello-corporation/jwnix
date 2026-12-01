#ifndef JWNIX_RAMFS_H
#define JWNIX_RAMFS_H

#include <unix.h>

struct inode {
    struct inode *parent;
    char name[NAME_BYTES];
    bool directory;
    int size, opens;
    int (*command)(int, char **);
    u8 data[FILE_BYTES];
};

enum lookup { LOOKUP, CREATE_FILE, CREATE_DIR };

void ramfs_init(void);
struct inode *inode_lookup(const char *path, enum lookup mode);
struct inode *inode_child(struct inode *dir, const char *name, size_t len);
int inode_type(const struct inode *node);
int inode_readdir(const struct inode *dir, int *pos, struct dirent *entry);

struct task;
void files_init(void);
int files_inherit(struct task *task, int in, int out);
void files_close(struct task *task);

#endif
