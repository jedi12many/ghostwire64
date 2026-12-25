#include "savefile.h"

#include <stdio.h>

int savefile_write(const char *path, const Campaign *c)
{
    uint8_t buf[CAM_SAVE_MAX];
    char temp[260];
    uint16_t len = campaign_save(c, buf, sizeof buf);
    FILE *f;
    int ok;

    if (!len || snprintf(temp, sizeof temp, "%s.tmp", path) >=
                    (int)sizeof temp) {
        return 0;
    }
    /* Write beside the old save and swap, so a crash leaves one whole. */
    f = fopen(temp, "wb");
    if (!f) {
        return 0;
    }
    ok = fwrite(buf, 1, len, f) == len;
    ok = fclose(f) == 0 && ok;
    if (ok && rename(temp, path) != 0) {
        /* Windows will not rename over a file. */
        ok = remove(path) == 0 && rename(temp, path) == 0;
    }
    if (!ok) {
        remove(temp);
    }
    return ok;
}

int savefile_read(const char *path, Campaign *c)
{
    uint8_t buf[CAM_SAVE_MAX];
    size_t len;
    FILE *f = fopen(path, "rb");

    if (!f) {
        return SAVEFILE_NO_FILE;
    }
    len = fread(buf, 1, sizeof buf, f);
    fclose(f);
    return campaign_load(c, buf, (uint16_t)len);
}
