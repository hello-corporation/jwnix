#ifndef JWNIX_FIRMWARE_H
#define JWNIX_FIRMWARE_H

#define STAGE_RESET 0
#define STAGE_OPTION 1
#define STAGE_BOOT 2
#define STAGE_REAL 3
#define STAGE_PROTECTED 4
#define STAGE_EFI 5

#ifndef __ASSEMBLER__
#include <stdbool.h>

bool workspace_requested(const char *stage);
int firmware_workspace(unsigned stage);
#endif

#endif
