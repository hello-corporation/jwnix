#include <ramfs.h>
#include <string.h>
#include <task.h>

_Static_assert(PATH_BYTES >= (INODES - 1) * NAME_BYTES + 1, "cwd paths must fit");

static struct inode inodes[INODES];

void ramfs_init(void)
{
    inodes[0].parent = inodes;
    inodes[0].directory = true;
    current->cwd = inodes;
}

struct inode *inode_child(struct inode *dir, const char *name, size_t len)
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

struct inode *inode_lookup(const char *path, enum lookup mode)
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

        struct inode *node = inode_child(dir, name, len);
        if (node) {
            if (!*path)
                return path[-1] == '/' && !node->directory ? 0 : node;
            dir = node;
            continue;
        }
        if (*path || mode == LOOKUP || len >= NAME_BYTES ||
            (path[-1] == '/' && mode == CREATE_FILE))
            return 0;
        for (int i = 1; i < INODES; i++) {
            node = &inodes[i];
            if (!node->name[0] && !node->opens) {
                node->parent = dir;
                node->directory = mode == CREATE_DIR;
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

int inode_type(const struct inode *node)
{
    if (node->directory)
        return T_DIRECTORY;
    return node->command ? T_COMMAND : T_FILE;
}

int stat(const char *path, struct stat *info)
{
    struct inode *node = inode_lookup(path, LOOKUP);
    if (!node || !info)
        return -1;
    *info = (struct stat){ inode_type(node), node->size };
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
    struct inode *dir = inode_lookup(path, LOOKUP);
    if (!dir || !dir->directory)
        return -1;
    current->cwd = dir;
    return 0;
}

int mkdir(const char *path)
{
    if (inode_lookup(path, LOOKUP))
        return -1;
    return inode_lookup(path, CREATE_DIR) ? 0 : -1;
}

int rmdir(const char *path)
{
    struct inode *node = inode_lookup(path, LOOKUP);
    if (!node || node == inodes || !node->directory || node->opens)
        return -1;
    if (task_uses_cwd(node))
        return -1;
    for (int i = 1; i < INODES; i++)
        if (inodes[i].parent == node && inodes[i].name[0])
            return -1;
    node->name[0] = 0;
    return 0;
}

int unlink(const char *path)
{
    struct inode *node = inode_lookup(path, LOOKUP);
    if (!node || node->directory || node->command)
        return -1;
    node->name[0] = 0;
    return 0;
}

int inode_readdir(const struct inode *dir, int *pos, struct dirent *entry)
{
    while (*pos < INODES) {
        struct inode *node = &inodes[(*pos)++];
        if (node->name[0] && node->parent == dir) {
            memcpy(entry->name, node->name, strlen(node->name) + 1);
            entry->type = inode_type(node);
            return 1;
        }
    }
    return 0;
}
