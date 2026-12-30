/* Decides which functions share a page and where in the page window each page
 * goes, from a recording of the game being played (profile.c). Runs on the PC;
 * see pager.py, which writes the first file and reads the last.
 *
 *   place functions.txt trace.bin layout.txt WINDOW MAXPAGE SEED
 *
 * functions.txt: "f NAME SIZE item item ..." and "i ID SIZE" for the constants
 * a page needs one copy of. trace.bin: 16 bit indexes of functions, in order.
 * It prints what the layout costs: the search is a matter of luck, so pager.py
 * runs a few with different seeds and keeps the best.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXF 1500
#define MAXI 4000
#define GRAIN 256
#define LOAD_COST 150           /* a load costs this many bytes extra      */
#define PAGE_COST 280           /* and so does rounding up to whole grains */
/* A turn of the game's loop: these run once for each picture, and once for
 * each step of the rules, of which a picture has several. */
#define MARKER   "_read_keys__main64"
#define MARKER_2 "_hub_ui_tick"
/* The cam is the slowest thing to draw, and the minigames, which are most of the
 * recording, have pictures to spare: what is copied for the cam counts for
 * more. */
#define CAM      "_people__mission_draw"
#define CAM_WEIGHT 4
#define TURNS    100000          /* no more than this many are looked at    */

static char name[MAXF][64];
static int size[MAXF], items[MAXF][400], nitems[MAXF], nf;
static int isize[MAXI];
static int bank[MAXF];          /* which page a function is in             */
static int nb, bsize[MAXF], at[MAXF];
static double trg[400][400];
static unsigned short *trace;
static long nt;

static int union_size(int a, int b)
{
    static int mark[MAXI], stamp;
    int f, i, total = 0;

    ++stamp;
    for (f = 0; f < nf; ++f) {
        if (bank[f] != a && bank[f] != b) {
            continue;
        }
        total += size[f];
        for (i = 0; i < nitems[f]; ++i) {
            if (mark[items[f][i]] != stamp) {
                mark[items[f][i]] = stamp;
                total += isize[items[f][i]];
            }
        }
    }
    return total;
}

static void merge(int a, int b)
{
    int f;

    for (f = 0; f < nf; ++f) {
        if (bank[f] == b) {
            bank[f] = a;
        }
    }
}

/* Which turns each function took part in, a bit each. */
static unsigned long long *seen[MAXF];
static int words, npics[MAXF], psize[MAXF];

static int in_either(int a, int b)
{
    int i, n = 0;

    for (i = 0; i < words; ++i) {
        n += __builtin_popcountll(seen[a][i] | seen[b][i]);
    }
    return n;
}

/* What it saves for two pages to be one, if each comes in once for every turn
 * that wants something of it. */
static double gain(int a, int b, int maxpage)
{
    int both, either;

    if (!npics[a] || !npics[b]) {
        return 0;
    }
    either = in_either(a, b);
    if (either == npics[a] + npics[b]) {
        return 0;
    }
    both = union_size(a, b);
    if (both > maxpage) {
        return 0;
    }
    return (double)npics[a] * (psize[a] + PAGE_COST) +
           (double)npics[b] * (psize[b] + PAGE_COST) -
           (double)either * (both + PAGE_COST);
}

/* There are only so many pages: put together what does it the least harm. */
static void crowd(int maxpage, int most)
{
    int i, j, k, n, a, b;

    for (i = 0, n = 0; i < nf; ++i) {
        n += bank[i] == i;
    }
    for (; n > most; --n) {
        double best = -1e30, g;

        a = b = -1;
        for (i = 0; i < nf; ++i) {
            for (j = i + 1; bank[i] == i && j < nf; ++j) {
                int both, some;

                if (bank[j] != j || psize[i] + psize[j] > maxpage) {
                    continue;
                }
                both = psize[i] + psize[j];
                some = npics[i] + npics[j];
                g = (double)npics[i] * psize[i] + (double)npics[j] * psize[j] -
                    (double)some * both;
                if (g > best) {
                    best = g;
                    a = i;
                    b = j;
                }
            }
        }
        if (a < 0) {
            return;
        }
        merge(a, b);
        for (k = 0; k < words; ++k) {
            seen[a][k] |= seen[b][k];
        }
        npics[a] = in_either(a, a);
        psize[a] = union_size(a, a);
    }
}

static void group(int maxpage)
{
    static double g[MAXF][MAXF];
    int marker, second, i, j, pic = 0, every;
    long t;

    for (marker = 0; marker < nf && strcmp(name[marker], MARKER); ++marker) {
    }
    for (second = 0; second < nf && strcmp(name[second], MARKER_2);
         ++second) {
    }
    for (t = 0; t < nt; ++t) {
        pic += trace[t] == marker || trace[t] == second;
    }
    every = pic / TURNS + 1;             /* a few hundred at a time */
    pic /= every;
    words = pic / 64 + 1;
    for (i = 0; i < nf; ++i) {
        seen[i] = calloc((size_t)words, sizeof **seen);
        psize[i] = union_size(i, i);
    }
    for (t = 0, pic = 0; t < nt; ++t) {
        if (pic / 640 % every == 0) {
            j = pic / 640 / every * 640 + pic % 640;
            if (j / 64 < words) {
                seen[trace[t]][j / 64] |= 1ull << j % 64;
            }
        }
        pic += trace[t] == marker || trace[t] == second;
    }
    for (i = 0; i < nf; ++i) {
        npics[i] = in_either(i, i);
    }
    for (i = 0; i < nf; ++i) {
        for (j = i + 1; j < nf; ++j) {
            g[i][j] = gain(i, j, maxpage);
        }
    }
    for (;;) {
        int a = 0, b = 0, k;
        double best = 0;

        for (i = 0; i < nf; ++i) {
            for (j = i + 1; bank[i] == i && j < nf; ++j) {
                if (g[i][j] > best) {
                    best = g[i][j];
                    a = i;
                    b = j;
                }
            }
        }
        if (best <= 0) {
            break;
        }
        merge(a, b);
        for (k = 0; k < words; ++k) {
            seen[a][k] |= seen[b][k];
        }
        npics[a] = in_either(a, a);
        psize[a] = union_size(a, a);
        for (k = 0; k < nf; ++k) {
            g[k < b ? k : b][k < b ? b : k] = 0;
            if (k != a && bank[k] == k) {
                g[k < a ? k : a][k < a ? a : k] = gain(a, k, maxpage);
            }
        }
    }
}

static int grains(int b)
{
    return (bsize[b] + GRAIN - 1) / GRAIN;
}

static int overlap(int a, int b)
{
    return at[a] < at[b] + grains(b) && at[b] < at[a] + grains(a);
}

static double cost_of(int b)
{
    double c = 0;
    int k;

    for (k = 0; k < nb; ++k) {
        if (k != b && overlap(b, k)) {
            c += trg[b][k] * (bsize[b] + LOAD_COST) +
                 trg[k][b] * (bsize[k] + LOAD_COST);
        }
    }
    return c;
}

/* What really gets loaded, in all and by page. */
static unsigned char *visit, *weight;
static unsigned char *heavy;            /* the same for the trace          */
static long nv, came[400];

#define PIECE 4000              /* visits, for trying things out on a part */

/* The cost of it, and what that is in loads and bytes. */
static double replay(long *loads, double *copied, int part)
{
    static int in[400], own[256];
    double bytes = 0, cost = 0;
    long t;
    int k;

    if (!visit) {                       /* the pages in turn, only once */
        int last = -1;

        visit = malloc((size_t)nt + 1);
        weight = malloc((size_t)nt + 1);
        for (t = 0; t < nt; ++t) {
            if (bank[trace[t]] != last) {
                last = bank[trace[t]];
                weight[nv] = heavy[t];
                visit[nv++] = (unsigned char)last;
            }
        }
    }
    memset(in, 0, sizeof in);
    memset(came, 0, sizeof came);
    for (k = 0; k < 256; ++k) {
        own[k] = 399;
    }
    *loads = 0;
    for (t = 0; t < nv; ++t) {
        int b = visit[t];

        if (part > 1 && t % PIECE == 0) {
            t += (long)PIECE * (t ? part - 1 : 0);
            if (t >= nv) {
                break;
            }
            b = visit[t];
        }
        if (!in[b]) {
            int end = at[b] + grains(b);

            for (k = at[b]; k < end; ++k) {
                in[own[k]] = 0;
                own[k] = b;
            }
            in[b] = 1;
            came[b] += weight[t];
            ++*loads;
            bytes += bsize[b];
            cost += (double)weight[t] * (bsize[b] + LOAD_COST);
        }
    }
    *copied = bytes;
    return cost;
}

static unsigned long long s = 88172645463325252ull;

static double frand(void)
{
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return (double)(s >> 11) / 9007199254740992.0;
}

/* Move the pages that come in most somewhere else, one or two at a time, for
 * better and at first now and then a little worse, going by the recording itself: a
 * part of it for the most of the time. */
static double refine(int window, int tries)
{
    static int best_at[MAXF];
    double best, now, cost, full, temp, bytes;
    long loads, was[400];
    int i, b, k, old[2], who[2], n, part = (int)(nv / 250000) + 1;

    replay(&loads, &bytes, 1);
    memcpy(best_at, at, sizeof best_at);
    best = cost = replay(&loads, &bytes, part);
    memcpy(was, came, sizeof was);
    for (i = 0; i < tries; ++i) {
        double sum = 0, pick;

        temp = cost * 0.00005 * (1 - (double)i / tries) * (1 - (double)i / tries);
        for (b = 0; b < nb; ++b) {
            sum += (double)was[b] * bsize[b];
        }
        n = frand() < 0.5 ? 1 : 2;
        for (k = 0; k < n; ++k) {
            pick = frand() * sum;
            for (b = 0; b < nb - 1 && pick >= (double)was[b] * bsize[b]; ++b) {
                pick -= (double)was[b] * bsize[b];
            }
            who[k] = b;
            old[k] = at[b];
            at[b] = (int)(frand() * (window - grains(b) + 1));
        }
        now = replay(&loads, &bytes, part);
        if (now <= cost || frand() < temp / (temp + (now - cost) * 3)) {
            cost = now;
            memcpy(was, came, sizeof was);
            if (cost < best) {
                best = cost;
                memcpy(best_at, at, sizeof best_at);
            }
        } else {
            while (k--) {
                at[who[k]] = old[k];
            }
        }
    }
    memcpy(at, best_at, sizeof best_at);
    full = replay(&loads, &bytes, 1);
    fprintf(stderr, "refined: %ld loads, %.0f bytes, cost %.0f\n", loads, bytes,
            full);
    return full;
}

int main(int argc, char **argv)
{
    static char line[20000];
    static int order[400], best_at[MAXF], used[MAXF];
    int window, maxpage, i, j, k, round;
    double best = 1e30;
    long t, loads;
    FILE *f;

    if (argc != 7) {
        return 2;
    }
    s += 1000003ull * (unsigned long long)atoi(argv[6]);
    window = atoi(argv[4]) / GRAIN;
    maxpage = atoi(argv[5]);
    f = fopen(argv[1], "r");
    while (fgets(line, sizeof line, f)) {
        char *p = strtok(line, " \n");

        if (*p == 'i') {
            i = atoi(strtok(0, " \n"));
            isize[i] = atoi(strtok(0, " \n"));
        } else {
            strcpy(name[nf], strtok(0, " \n"));
            size[nf] = atoi(strtok(0, " \n"));
            while ((p = strtok(0, " \n")) != 0) {
                items[nf][nitems[nf]++] = atoi(p);
            }
            bank[nf] = nf;
            ++nf;
        }
    }
    fclose(f);
    f = fopen(argv[2], "rb");
    fseek(f, 0, SEEK_END);
    nt = ftell(f) / 2;
    rewind(f);
    trace = malloc((size_t)nt * 2 + 2);
    nt = (long)fread(trace, 2, (size_t)nt, f);
    fclose(f);

    /* Which pictures are of the cam: from one turn of the loop to the next. */
    heavy = malloc((size_t)nt + 1);
    for (t = 0, j = 0; t < nt; t = j) {
        int cam = 0;

        for (j = (int)t; j < nt; ++j) {
            cam |= !strcmp(name[trace[j]], CAM);
            if (j > t && !strcmp(name[trace[j]], MARKER)) {
                break;
            }
        }
        memset(heavy + t, cam ? CAM_WEIGHT : 1, (size_t)(j - t));
    }

    group(maxpage);
    /* What never ran goes with its neighbours in the file. */
    for (t = 0; t < nt; ++t) {
        used[trace[t]] = 1;
    }
    for (i = 1; i < nf; ++i) {
        if (!used[i] && bank[i] == i) {
            for (j = i - 1; j >= 0 && j > i - 40; --j) {
                if (!used[j] && union_size(bank[j], i) <= maxpage) {
                    merge(bank[j], i);
                    break;
                }
            }
        }
    }
    for (i = 0; i < nf; ++i) {
        psize[i] = bank[i] == i ? union_size(i, i) : 0;
    }
    crowd(maxpage, 238);
    for (i = 0; i < nf; ++i) {
        for (j = 0; j < nb && order[j] != bank[i]; ++j) {
        }
        if (j == nb) {
            order[nb++] = bank[i];
        }
    }
    if (nb > 250) {
        fprintf(stderr, "too many pages: %d\n", nb);
        return 1;
    }
    for (j = 0; j < nb; ++j) {
        bsize[j] = union_size(order[j], order[j]);
    }
    for (i = 0; i < nf; ++i) {
        for (j = 0; order[j] != bank[i]; ++j) {
        }
        bank[i] = j;
    }

    /* How often each page comes back after which others. */
    {
        static int recent[400];
        int len = 0, last = -1;

        for (t = 0; t < nt; ++t) {
            int b = bank[trace[t]];

            if (b == last) {
                continue;
            }
            last = b;
            for (k = 0; k < len && recent[k] != b; ++k) {
            }
            if (k < len) {
                for (i = 0; i < k; ++i) {
                    trg[b][recent[i]] += heavy[t];
                }
            } else {
                ++len;
            }
            memmove(recent + 1, recent, (size_t)k * sizeof recent[0]);
            recent[0] = b;
        }
    }

    for (round = 0; round < 6; ++round) {
        double temp, start = 0, bytes, cost;
        long step, steps = 700000;

        for (i = 0; i < nb; ++i) {
            at[i] = (int)(frand() * (window - grains(i) + 1));
        }
        for (i = 0; i < nb; ++i) {
            start += cost_of(i);
        }
        start /= nb;
        for (step = 0; step < steps; ++step) {
            int b = (int)(frand() * nb), was = at[b];
            double before = cost_of(b), after, x;

            x = 1 - (double)step / (double)steps;
            temp = start * x * x * x * x * x * 0.5 + 1;
            at[b] = (int)(frand() * (window - grains(b) + 1));
            after = cost_of(b);
            if (after > before && frand() > 1 / (1 + (after - before) / temp
                    * (1 + (after - before) / temp))) {
                at[b] = was;
            }
        }
        cost = replay(&loads, &bytes, 1);
        fprintf(stderr, "try %d: %d pages, %ld loads, %.0f bytes\n", round, nb,
                loads, bytes);
        if (cost < best) {
            best = cost;
            memcpy(best_at, at, sizeof best_at);
        }
    }
    memcpy(at, best_at, sizeof at);
    {
        double cost = refine(window, 30000);

        if (cost < best) {
            best = cost;
            memcpy(best_at, at, sizeof best_at);
        }
    }
    printf("%.0f\n", best);
    f = fopen(argv[3], "w");
    for (j = 0; j < nb; ++j) {
        fprintf(f, "page %d\n", best_at[j] * GRAIN);
        for (i = 0; i < nf; ++i) {
            if (bank[i] == j) {
                fprintf(f, "  %s\n", name[i]);
            }
        }
    }
    fclose(f);
    return 0;
}
