#ifndef JWNIX_EDITOR_H
#define JWNIX_EDITOR_H

#include <unix.h>

struct editor {
    char text[FILE_BYTES], path[PATH_BYTES];
    struct tty_size size;
    const char *message;
    int length, cursor, top, left, goal, pending;
    bool insert, dirty, final_newline, absolute_path;
};

int editor_open(struct editor *edit, const char *path, bool absolute_path);
void editor_draw(struct editor *edit, int first_row, int status_row);
bool editor_key(struct editor *edit, int c, int status_row);

#endif
