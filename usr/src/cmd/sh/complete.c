/* Adapted from Toybox sh. See LICENSE. */
#include "sh.h"
#include <string.h>

static bool next_match(int fd, struct dirent *entry, const char *prefix, size_t len, bool dirs)
{
    while (readdir(fd, entry) > 0) {
        if (dirs && entry->type != T_DIRECTORY)
            continue;
        if (entry->name[0] == '.' && *prefix != '.')
            continue;
        if (strlen(entry->name) >= len && !memcmp(entry->name, prefix, len))
            return true;
    }
    return false;
}

static int append_completion(int tty, char *line, int len, const char *suffix, int quote, int type)
{
    char escaped[4 * NAME_BYTES + 2];
    char *out = escaped;
    for (; *suffix; suffix++) {
        char c = *suffix;
        if (quote == '\'' && c == '\'') {
            *out++ = '\'';
            *out++ = '\\';
            *out++ = '\'';
        } else if ((quote == '"' && (c == '"' || c == '\\')) ||
                   (!quote && (blank(c) || operator_char(c) || c == '\'' ||
                               c == '"' || c == '\\' || c == '#'))) {
            *out++ = '\\';
        }
        *out++ = c;
    }
    if (type == T_DIRECTORY) {
        *out++ = '/';
    } else if (type) {
        if (quote)
            *out++ = quote;
        *out++ = ' ';
    }
    int n = out - escaped;
    if (n <= LINE_BYTES - 1 - len) {
        memcpy(line + len, escaped, n);
        len += n;
        line[len] = 0;
        write(tty, escaped, n);
    }
    return len;
}

int sh_complete(int tty, char *line, int len)
{
    char prefix[LINE_BYTES], path[LINE_BYTES];
    const char *next = line;
    bool command = true, redirect = false, dirs = false;
    int quote = 0;
    for (;;) {
        while (blank(*next))
            next++;
        if (!*next) {
            prefix[0] = 0;
            break;
        }
        if (*next == '#')
            return len;
        char *out = prefix;
        int token = sh_word(&next, &out, prefix + sizeof prefix, &quote);
        if (token == BAD)
            return len;
        if (token == WORD && !*next)
            break;
        quote = 0;
        if (token == WORD) {
            if (redirect) {
                redirect = false;
            } else if (command) {
                dirs = !strcmp(prefix, "cd") || !strcmp(prefix, "chdir");
                command = false;
            }
        } else if (token == '<' || token == '>' || token == APPEND) {
            redirect = true;
        } else {
            command = true;
            redirect = dirs = false;
        }
    }

    char *base = prefix;
    for (char *p = prefix; *p; p++)
        if (*p == '/')
            base = p + 1;
    size_t n = strlen(base);
    if (n >= NAME_BYTES)
        return len;
    bool search_path = command && !redirect && base == prefix;
    const char *dir = ".";
    if (base != prefix) {
        memcpy(path, prefix, base - prefix);
        path[base - prefix] = 0;
        dir = path;
    }
    dirs = dirs && !redirect;

    struct dirent entry, matches[INODES];
    char common[NAME_BYTES];
    int count = 0;
    const char *next_dir = getpath();
    char path_dir[PATH_BYTES];
    while (!search_path || nextpath(&next_dir, path_dir)) {
        if (search_path)
            dir = path_dir;
        int fd = open(dir, O_READ);
        while (next_match(fd, &entry, base, n, dirs)) {
            if (command && !redirect &&
                (search_path || entry.type != T_DIRECTORY) &&
                !command_at(dir, entry.name))
                continue;
            int index = 0;
            while (index < count && strcmp(matches[index].name, entry.name))
                index++;
            if (index < count)
                continue;
            if (!count) {
                memcpy(common, entry.name, strlen(entry.name) + 1);
            } else {
                size_t i = n;
                while (common[i] && common[i] == entry.name[i])
                    i++;
                common[i] = 0;
            }
            matches[count++] = entry;
        }
        close(fd);
        if (!search_path)
            break;
    }
    if (!count)
        return len;
    if (count == 1 || common[n])
        return append_completion(tty, line, len, common + n, quote, count == 1 ? matches[0].type : 0);

    print(tty, "\n");
    for (int i = 0; i < count; i++) {
        print(tty, matches[i].name);
        print(tty, matches[i].type == T_DIRECTORY ? "/  " : "  ");
    }
    print(tty, "\n@ ");
    print(tty, line);
    return len;
}
