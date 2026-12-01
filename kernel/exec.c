#include <ramfs.h>
#include <string.h>
#include <task.h>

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
    struct inode *parent = inode_lookup(dir, LOOKUP);
    return parent && parent->directory ? inode_child(parent, name, strlen(name)) : 0;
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
        node = inode_lookup(name, LOOKUP);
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
    u8 *code = current->code;
    memcpy(code, node->data + AOUT_HEADER, node->size - AOUT_HEADER);
    return ((int (*)(int, char **))code)(argc, argv);
}

int exec_run(const char *path)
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
