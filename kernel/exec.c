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

/* The old argv can point into the old stack, image, or argument buffer. */
static int copy_args(char **argv)
{
    char text[ARG_BYTES];
    size_t used = 0;
    int argc = 0;
    for (; argv[argc]; argc++) {
        if (argc == ARGS)
            return -1;
        size_t size = strlen(argv[argc]) + 1;
        if (size > sizeof text - used)
            return -1;
        memcpy(text + used, argv[argc], size);
        used += size;
    }

    memcpy(current->args, text, used);
    char *word = current->args;
    for (int i = 0; i < argc; i++) {
        current->arg_vector[i] = word;
        word += strlen(word) + 1;
    }
    current->arg_vector[argc] = 0;
    current->argc = argc;
    current->argv = current->arg_vector;
    return 0;
}

static _Noreturn void enter_program(void)
{
    task_exit(current->entry(current->argc, current->argv));
}

extern _Noreturn void restart_stack(void *top, void (*start)(void));

int exec(const char *path, char **argv, int in, int out)
{
    bool found;
    struct inode *node = find_command(path, &found);
    if (!node) {
        error(path ? path : "exec", found ? "cannot execute" : "not found");
        return -1;
    }
    char *default_argv[] = { (char *)path, 0 };
    if (!argv)
        argv = current->argv;
    if (!argv || !argv[0])
        argv = default_argv;
    if (copy_args(argv) < 0) {
        error(path, "arguments too large");
        return -1;
    }

    current->entry = node->command;
    if (!current->entry) {
        memcpy(current->code, node->data + AOUT_HEADER, node->size - AOUT_HEADER);
        current->entry = (int (*)(int, char **))current->code;
    }
    files_exec(in, out);
    restart_stack(current->stack + sizeof current->stack / sizeof current->stack[0],
                  enter_program);
}
