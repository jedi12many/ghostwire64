/* savefile.h on the C64: files on the drive the game came from. */
#include <string.h>
#include "savefile.h"
#include "shell64.h"

/* The KERNAL reads these while its ROM is in, so they stay below it. */
static uint8_t disk_buf[CAM_SAVE_MAX];

/* It lies in the picture being drawn, as campaign.c's does, so that one has
 * to be started again. A cell with the colours of an empty one is taken to be
 * empty, so these get others: the first 4K is 512 cells. */
static void spoil(void)
{
    gfx_now = 0;
    memset((void *)0x0400, 0x10, 512);
}

int savefile_write(const char *path, const Campaign *c)
{
    uint16_t len = campaign_save(c, disk_buf, sizeof disk_buf);

    spoil();
    return len && disk_write(path, disk_buf, len);
}

int savefile_read(const char *path, Campaign *c)
{
    unsigned len = disk_read(path, disk_buf, sizeof disk_buf);

    spoil();
    return len ? campaign_load(c, disk_buf, (uint16_t)len)
               : SAVEFILE_NO_FILE;
}

/* One byte an option is plenty here. */
void savefile_write_options(const char *path, const unsigned *v, int n)
{
    int i;

    (void)path;
    spoil();
    for (i = 0; i < n; ++i) {
        disk_buf[i] = (uint8_t)v[i];
    }
    disk_write("GHOSTWIRE.CFG", disk_buf, (unsigned)n);
}

int savefile_read_options(const char *path, unsigned *v, int cap)
{
    int n = (int)disk_read("GHOSTWIRE.CFG", disk_buf, (unsigned)cap), i;

    (void)path;
    spoil();
    for (i = 0; i < n; ++i) {
        v[i] = disk_buf[i];
    }
    return n;
}
