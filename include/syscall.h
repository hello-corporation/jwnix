#ifndef JWNIX_SYSCALL_H
#define JWNIX_SYSCALL_H

enum {
    SYS_READ = 0, SYS_WRITE = 1, SYS_OPEN = 2, SYS_CLOSE = 3,
    SYS_STAT = 4, SYS_FSTAT = 5, SYS_LSEEK = 8, SYS_IOCTL = 16,
    SYS_PIPE = 22, SYS_DUP = 32, SYS_DUP2 = 33, SYS_GETPID = 39,
    SYS_EXEC = 59, SYS_EXIT = 60, SYS_FTRUNCATE = 77, SYS_READDIR = 78,
    SYS_GETCWD = 79, SYS_CHDIR = 80, SYS_MKDIR = 83, SYS_RMDIR = 84,
    SYS_UNLINK = 87
};

#define NAME_BYTES 32
#define TTY_ROWS 25
#define TTY_COLS 80

enum { O_READ, O_WRITE, O_APPEND, O_UPDATE, O_CLOEXEC = 4 };
enum { SEEK_SET, SEEK_CUR, SEEK_END };
enum { T_FILE = 1, T_DIRECTORY, T_COMMAND, T_TTY, T_PIPE };

struct stat {
    int type, size;
};

struct dirent {
    char name[NAME_BYTES];
    int type;
};

enum { TTY_KEY, TTY_SIZE, TTY_MOVE, TTY_ERASE, TTY_CLEAR };
enum { KEY_UP = 256, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_F1, KEY_F10,
       KEY_ALT_1, KEY_ALT_2, KEY_ALT_3 };

struct tty_size {
    int rows, cols;
};

struct tty_cursor {
    int row, col;
};

#endif
