/* savegame.dat on the PC. The format itself lives in core/campaign.c. */
#ifndef SAVEFILE_H
#define SAVEFILE_H

#include "campaign.h"

#define SAVEFILE_NAME "savegame.dat"
#define SAVEFILE_NO_FILE 0xFF

/* 1 on success. An existing save survives a failed write. */
int savefile_write(const char *path, const Campaign *c);
/* A CAM_LOAD_* code, or SAVEFILE_NO_FILE. */
int savefile_read(const char *path, Campaign *c);

#endif
