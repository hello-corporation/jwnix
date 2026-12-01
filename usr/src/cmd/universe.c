#include <commands.h>
#include <string.h>
#include <unix.h>

static const char kinds[][4] = { "bin", "etc", "lib", "src", "var" };

static int line(const char *path)
{
    return print(1, path) || print(1, "\n") ? -1 : 1;
}

static bool valid_part(const char *start, size_t len)
{
    return len && !(len == 1 && start[0] == '.') &&
           !(len == 2 && start[0] == '.' && start[1] == '.');
}

static bool valid_name(const char *name, bool nested)
{
    const char *start = name;
    for (const char *p = name; ; p++) {
        if (*p == '\n' || *p == '\r')
            return false;
        if (*p && *p != '/')
            continue;
        if (!valid_part(start, p - start))
            return false;
        if (!*p || !nested)
            return !*p;
        start = p + 1;
    }
}

static bool valid_prefix(const char *prefix)
{
    if (*prefix != '/')
        return false;
    for (const char *p = prefix; *p; p++)
        if (*p == ':' || *p == '\r' || *p == '\n')
            return false;
    return true;
}

static int entry(const char *prefix, const char *kind, const char *name, bool existing)
{
    char path[PATH_BYTES];
    size_t used = strlen(prefix), type = strlen(kind), len = strlen(name);
    while (used && prefix[used - 1] == '/')
        used--;
    if (used + type + len + 2 + (type != 0) > sizeof path)
        return existing ? 0 : -1;
    memcpy(path, prefix, used);
    path[used++] = '/';
    if (type) {
        memcpy(path + used, kind, type);
        used += type;
        path[used++] = '/';
    }
    memcpy(path + used, name, len + 1);
    struct stat info;
    return existing && stat(path, &info) < 0 ? 0 : line(path);
}

static int lookup_worlds(const char *kind, const char *name)
{
    char text[FILE_BYTES + 1];
    int fd = open("/etc/worlds", O_READ);
    if (fd < 0)
        return error("/etc/worlds", "cannot open");
    int len = read(fd, text, FILE_BYTES);
    close(fd);
    if (len < 0)
        return error("/etc/worlds", "cannot read");
    text[len] = 0;
    int found = 0;
    for (char *row = text, *next; row < text + len; row = next) {
        next = row;
        while (next < text + len && *next != '\n') {
            if (!*next)
                return error("/etc/worlds", "unexpected NUL");
            next++;
        }
        *next++ = 0;
        const char *first = row;
        while (*first == ' ' || *first == '\t')
            first++;
        if (!*first || *first == '#')
            continue;
        if (!valid_prefix(row))
            return error("/etc/worlds", "expected one absolute prefix per line");
        int result = 0;
        if (!name) {
            result = line(row);
        } else if (kind) {
            result = entry(row, kind, name, true);
        } else {
            for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
                int match = entry(row, kinds[i], name, true);
                if (match < 0)
                    return error("name", "write failed");
                result |= match;
            }
        }
        if (result < 0)
            return error("universe", "write failed");
        found |= result;
    }
    return found || !name ? 0 : 1;
}

int universe(int argc, char **argv)
{
    const char *command = argv[0];
    for (const char *p = command; *p; p++)
        if (*p == '/')
            command = p + 1;
    if (!strcmp(command, "place")) {
        if (argc == 2 && valid_name(argv[1], false))
            return lookup_worlds("src", argv[1]);
        if (argc == 3 && valid_prefix(argv[1]) && valid_name(argv[2], false))
            return entry(argv[1], "src", argv[2], false) < 0 ?
                error("place", "cannot print path") : 0;
        return error("place", "usage: place [PREFIX] NAME");
    }
    if (!strcmp(command, "name"))
        return argc == 2 && valid_name(argv[1], false) ?
            lookup_worlds(0, argv[1]) : error("name", "usage: name NAME");
    if ((!strcmp(command, "world") &&
         (argc == 1 || (argc == 2 && !strcmp(argv[1], "list")))) ||
        (argc == 2 && !strcmp(argv[1], "worlds")))
        return lookup_worlds(0, 0);
    if (argc == 2 && valid_name(argv[1], true)) {
        for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
            size_t len = strlen(kinds[i]);
            if (strlen(argv[1]) > len && argv[1][len] == '/' &&
                !memcmp(argv[1], kinds[i], len))
                return lookup_worlds("", argv[1]);
        }
    }
    return error(command, "usage: universe worlds or universe [bin|etc|lib|src|var]/NAME");
}
