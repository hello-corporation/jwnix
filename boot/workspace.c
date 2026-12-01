#include <firmware.h>
#include <string.h>
#include <tty.h>
#include <workspace.h>

int ls(int argc, char **argv);
int cat(int argc, char **argv);

enum { ROOT = 3, README, NOTES };

static const char names[][7] = { "README", "notes" };
static const char readme[] =
    "Shaddai is running in firmware. Save to /notes to keep edits\n"
    "for this session. F10 leaves the workspace and resumes boot.\n";

static struct firmware_files {
    char notes[FILE_BYTES];
    int length, position[2], next_entry;
} *files;

static int entry_id(const char *path)
{
    if (!path || !*path)
        return -1;
    while (*path == '/')
        path++;
    if (!*path || !strcmp(path, ".") || !strcmp(path, ".."))
        return ROOT;
    for (int id = README; id <= NOTES; id++)
        if (!strcmp(path, names[id - README]))
            return id;
    return -1;
}

int getcwd(char *path, int size)
{
    if (!path || size < 2)
        return -1;
    memcpy(path, "/", 2);
    return 2;
}

int chdir(const char *path)
{
    return entry_id(path) == ROOT ? 0 : -1;
}

int stat(const char *path, struct stat *info)
{
    int id = entry_id(path);
    if (id < 0 || !info)
        return -1;
    info->type = id == ROOT ? T_DIRECTORY : T_FILE;
    info->size = id == README ? (int)sizeof readme - 1 : id == NOTES ? files->length : 0;
    return 0;
}

int open(const char *path, int mode)
{
    int id = entry_id(path);
    if (mode != O_READ && (id != NOTES || (mode != O_UPDATE && mode != O_WRITE)))
        return -1;
    if (id == ROOT)
        files->next_entry = README;
    if (id >= README)
        files->position[id - README] = 0;
    if (mode == O_WRITE)
        files->length = 0;
    return id;
}

int close(int fd)
{
    return fd >= ROOT && fd <= NOTES ? 0 : -1;
}

int readdir(int fd, struct dirent *entry)
{
    if (fd != ROOT || !entry)
        return -1;
    if (files->next_entry > NOTES)
        return 0;
    const char *name = names[files->next_entry++ - README];
    memcpy(entry->name, name, strlen(name) + 1);
    entry->type = T_FILE;
    return 1;
}

int istty(int fd)
{
    return (unsigned)fd < 3;
}

int ioctl(int fd, int request, void *arg)
{
    return istty(fd) ? terminal_ioctl(request, arg) : -1;
}

int read(int fd, void *data, int count)
{
    if (count < 0)
        return -1;
    if (fd == 0)
        return count ? terminal_read(data, count) : 0;
    if (fd != README && fd != NOTES)
        return -1;
    int *pos = &files->position[fd - README];
    int remaining = (fd == README ? (int)sizeof readme - 1 : files->length) - *pos;
    if (remaining <= 0)
        return 0;
    if (count > remaining)
        count = remaining;
    const char *text = fd == README ? readme : files->notes;
    memcpy(data, text + *pos, count);
    *pos += count;
    return count;
}

int write(int fd, const void *data, int count)
{
    if (count < 0)
        return -1;
    if (fd == 1 || fd == 2) {
        const u8 *bytes = data;
        for (int i = 0; i < count; i++)
            terminal_putchar(bytes[i]);
    } else if (fd == NOTES && count <= FILE_BYTES - files->position[NOTES - README]) {
        int *pos = &files->position[NOTES - README];
        memcpy(files->notes + *pos, data, count);
        *pos += count;
        if (*pos > files->length)
            files->length = *pos;
    } else {
        return -1;
    }
    return count;
}

int ftruncate(int fd, long length)
{
    if (fd != NOTES || length < 0 || length > FILE_BYTES)
        return -1;
    for (int i = files->length; i < length; i++)
        files->notes[i] = 0;
    files->length = length;
    return 0;
}

void workspace_shell(const char *stage)
{
    print(1, "Type help for firmware commands.\n");
    char line[LINE_BYTES + 1];
    for (;;) {
        print(1, "fw> ");
        int n = read(0, line, LINE_BYTES);
        if (n <= 0)
            return;
        if (line[n - 1] == '\n')
            n--;
        line[n] = 0;
        char *arg = line;
        while (*arg && *arg != ' ')
            arg++;
        if (*arg)
            *arg++ = 0;
        while (*arg == ' ')
            arg++;
        char *argv[] = { line, arg, 0 };
        if (!strcmp(line, "exit"))
            return;
        if (!strcmp(line, "help")) {
            print(1, "help, stage, ls, cat FILE, echo TEXT, clear, exit\n");
        } else if (!strcmp(line, "stage")) {
            print(1, stage);
            print(1, "\n");
        } else if (!strcmp(line, "ls")) {
            ls(*arg ? 2 : 1, argv);
        } else if (!strcmp(line, "cat") && *arg) {
            cat(2, argv);
        } else if (!strcmp(line, "echo")) {
            print(1, arg);
            print(1, "\n");
        } else if (!strcmp(line, "clear")) {
            terminal_ioctl(TTY_CLEAR, 0);
        } else if (*line) {
            error(line, "try help");
        }
    }
}

int firmware_workspace(unsigned stage)
{
    static const struct {
        char option[10], title[36];
    } stages[] = {
        [STAGE_RESET] = { "reset", "jwnix reset ROM / x86 real mode" },
        [STAGE_OPTION] = { "option", "SeaBIOS option ROM / x86 real mode" },
        [STAGE_BOOT] = { "boot", "BIOS boot sector / x86 real mode" },
        [STAGE_REAL] = { "real", "Kernel entry / x86 real mode" },
        [STAGE_PROTECTED] = { "protected", "Kernel entry / x86 protected mode" },
        [STAGE_EFI] = { "efi", "UEFI application / x86-64 long mode" },
    };
    if (stage >= sizeof stages / sizeof stages[0] || !workspace_requested(stages[stage].option)
        || !terminal_init(0))
        return 0;

    struct firmware_files scratch;
    scratch.length = 0;
    files = &scratch;
    shaddai_workspace(stages[stage].title, 0);
    return 1;
}
