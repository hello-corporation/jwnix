#include <commands.h>
#include <string.h>
#include <unix.h>

enum { RULES = 16, RECIPES = 32, MAKEFILE_BYTES = 4096 };
enum { NEW, BUILDING, DONE };

struct rule {
    char *target, *prerequisites;
    int first, end, state;
};

struct makefile {
    struct rule rules[RULES];
    char *recipes[RECIPES];
    int count, used;
};

static bool space(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static char *word(char **rest)
{
    while (space(**rest))
        (*rest)++;
    char *start = *rest;
    if (!*start)
        return 0;
    while (**rest && !space(**rest))
        (*rest)++;
    if (**rest)
        *(*rest)++ = 0;
    return start;
}

static struct rule *lookup_rule(struct makefile *file, const char *target)
{
    for (int i = 0; i < file->count; i++)
        if (!strcmp(file->rules[i].target, target))
            return &file->rules[i];
    return 0;
}

static bool parse(struct makefile *file, char *text)
{
    struct rule *rule = 0;
    while (*text) {
        char *line = text;
        while (*text && *text != '\n')
            text++;
        if (*text)
            *text++ = 0;
        if (*line == '\t') {
            if (!rule || file->used == RECIPES)
                return false;
            file->recipes[file->used++] = line + 1;
            rule->end = file->used;
            continue;
        }

        char *colon = 0;
        for (char *p = line; *p; p++) {
            if (*p == '#') {
                *p = 0;
                break;
            }
            if (*p == ':' && !colon)
                colon = p;
        }
        if (colon)
            *colon = 0;
        char *target = word(&line);
        if (!target && !colon)
            continue;
        if (!target || !colon || word(&line))
            return false;
        if (!strcmp(target, ".PHONY")) {
            rule = 0;
            continue;
        }
        if (file->count == RULES || lookup_rule(file, target))
            return false;
        rule = &file->rules[file->count++];
        *rule = (struct rule){ target, colon + 1, file->used, file->used, NEW };
    }
    return file->count > 0;
}

static int run_recipe(char *command)
{
    if (*command == '@')
        command++;
    else if (print(1, command) || print(1, "\n"))
        return error("make", "cannot write recipe");
    char *argv[] = { "/bin/sh", "-c", command, 0 };
    int pid = spawn(3, argv, 0, 1);
    return pid < 0 ? error("make", "no room for recipe task") : wait(pid);
}

static int build(struct makefile *file, const char *target)
{
    struct rule *rule = lookup_rule(file, target);
    if (!rule) {
        struct stat info;
        return stat(target, &info) < 0 ? error(target, "no make rule") : 0;
    }
    if (rule->state == DONE)
        return 0;
    if (rule->state == BUILDING)
        return error(target, "circular make rule");
    rule->state = BUILDING;

    char *prerequisites = rule->prerequisites, *name;
    while ((name = word(&prerequisites)))
        if (build(file, name))
            return 1;
    for (int i = rule->first; i < rule->end; i++)
        if (run_recipe(file->recipes[i]))
            return error(target, "recipe failed");
    rule->state = DONE;
    return 0;
}

int make_main(int argc, char **argv)
{
    char text[MAKEFILE_BYTES + 1];
    int fd = open("Makefile", O_READ);
    if (fd < 0)
        return error("make", "cannot open Makefile");
    int size = 0, n = 0;
    while (size < (int)sizeof text && (n = read(fd, text + size, sizeof text - size)) > 0)
        size += n;
    close(fd);
    if (size > MAKEFILE_BYTES || n < 0)
        return error("make", "cannot read Makefile within 4096 bytes");
    text[size] = 0;

    struct makefile file = {0};
    if (!parse(&file, text))
        return error("make", "expected targets and tab-indented recipes");
    if (argc == 1)
        return build(&file, file.rules[0].target);
    for (int i = 1; i < argc; i++)
        if (build(&file, argv[i]))
            return 1;
    return 0;
}
