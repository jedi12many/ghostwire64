/* Packs the boot code, the program and its overlays into a Magic Desk .CRT
 * image. Runs on the PC at build time.
 *
 *   mkcrt out.crt boot.bin program.prg overlay1 overlay2 ...
 *
 * Bank 0 is the boot code, with a directory at $100: four bytes a part, its
 * first bank, its length and a spare. Each part starts on a bank of its own
 * and keeps its two byte load address. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BANK      8192
#define BANKS_MAX 64
#define DIR       0x100

static unsigned char rom[BANKS_MAX * BANK];

static size_t read_file(const char *path, unsigned char *to, size_t room)
{
    FILE *f = fopen(path, "rb");
    size_t n;

    if (!f) {
        fprintf(stderr, "mkcrt: cannot open %s\n", path);
        exit(1);
    }
    n = fread(to, 1, room, f);
    if (fgetc(f) != EOF) {
        fprintf(stderr, "mkcrt: %s does not fit\n", path);
        exit(1);
    }
    fclose(f);
    return n;
}

static void big_endian(FILE *f, unsigned long v, int bytes)
{
    while (bytes--) {
        fputc((int)((v >> (bytes * 8)) & 0xFF), f);
    }
}

int main(int argc, char **argv)
{
    static const unsigned char name[32] = "GHOSTWIRE 64";
    int i, banks = 1, size;
    FILE *out;

    if (argc < 4) {
        fprintf(stderr, "usage: mkcrt out.crt boot.bin part...\n");
        return 1;
    }
    memset(rom, 0xFF, sizeof rom);
    read_file(argv[2], rom, DIR);
    for (i = 3; i < argc; ++i) {
        unsigned char *entry = rom + DIR + (i - 3) * 4;
        size_t n = read_file(argv[i], rom + (size_t)banks * BANK,
                             sizeof rom - (size_t)banks * BANK);

        entry[0] = (unsigned char)banks;
        entry[1] = (unsigned char)(n & 0xFF);
        entry[2] = (unsigned char)(n >> 8);
        entry[3] = 0;
        banks += (int)((n + BANK - 1) / BANK);
    }
    for (size = 8; size < banks; size *= 2) {
        /* cartridges come in powers of two */
    }

    out = fopen(argv[1], "wb");
    if (!out) {
        fprintf(stderr, "mkcrt: cannot write %s\n", argv[1]);
        return 1;
    }
    fwrite("C64 CARTRIDGE   ", 1, 16, out);
    big_endian(out, 0x40, 4);          /* header length */
    big_endian(out, 0x0100, 2);        /* version */
    big_endian(out, 19, 2);            /* Magic Desk */
    fputc(0, out);                     /* EXROM low: ROM at $8000 */
    fputc(1, out);                     /* GAME high */
    big_endian(out, 0, 6);
    fwrite(name, 1, sizeof name, out);
    for (i = 0; i < size; ++i) {
        fwrite("CHIP", 1, 4, out);
        big_endian(out, BANK + 16, 4);
        big_endian(out, 0, 2);         /* ROM */
        big_endian(out, (unsigned long)i, 2);
        big_endian(out, 0x8000, 2);
        big_endian(out, BANK, 2);
        fwrite(rom + (size_t)i * BANK, 1, BANK, out);
    }
    fclose(out);
    printf("%s: %d of %d banks used\n", argv[1], banks, size);
    return 0;
}
