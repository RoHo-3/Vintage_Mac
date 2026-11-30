/*
 * QR codes, made on the Mac (ISO/IEC 18004): any address becomes a code a
 * phone can scan. About and Help encode the Issues page; a web link the
 * writer Cmd-clicks is shown as one (about.c), since this Mac can't open
 * the modern web.
 *
 * Byte mode, error correction level M (about 15% recoverable), versions
 * 1-10 (21x21 to 57x57 modules, up to 213 bytes). All eight masks are
 * tried and the one with the lowest penalty kept, as the standard says.
 * No Toolbox calls here: it builds and is checked on a modern computer
 * against a QR reader (OpenCV) as well.
 */
#include "qr.h"
#include <string.h>

#define kMaxVer   10
#define kMaxSize  (17 + 4 * kMaxVer)     /* 57 */
#define kMaxCW    346                    /* codewords at version 10 */

/* Level M, per version: total codewords, EC codewords per block, then
   blocks and data codewords per block for the two groups. */
static const short kTotal[kMaxVer + 1] = { 0, 26, 44, 70, 100, 134, 172, 196, 242, 292, 346 };
static const unsigned char kEC[kMaxVer + 1]  = { 0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26 };
static const unsigned char kB1[kMaxVer + 1]  = { 0, 1, 1, 1, 2, 2, 4, 4, 2, 3, 4 };
static const unsigned char kD1[kMaxVer + 1]  = { 0, 16, 28, 44, 32, 43, 27, 31, 38, 36, 43 };
static const unsigned char kB2[kMaxVer + 1]  = { 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 1 };
static const unsigned char kD2[kMaxVer + 1]  = { 0, 0, 0, 0, 0, 0, 0, 0, 39, 37, 44 };
/* The second alignment-pattern centre (the first is always 6), and the
   step to the next, per version. */
static const unsigned char kAlign[kMaxVer + 1][3] = {
    {0,0,0}, {0,0,0}, {18,0,0}, {22,0,0}, {26,0,0}, {30,0,0}, {34,0,0},
    {22,38,0}, {24,42,0}, {26,46,0}, {28,50,0} };

static unsigned char gMod[kMaxSize][kMaxSize];   /* 1 = dark */
static unsigned char gFn[kMaxSize][kMaxSize];    /* 1 = a function module */
static short gSize, gVer;

static unsigned char gCW[kMaxCW];        /* data, then interleaved with EC */
static unsigned char gAll[kMaxCW];

/* ---- Reed-Solomon over GF(256), polynomial 0x11D ----------------------- */

static unsigned char GMul(unsigned char a, unsigned char b)
{
    unsigned short r = 0;
    short i;
    for (i = 7; i >= 0; i--) {
        r = (unsigned short)((r << 1) ^ ((r >> 7) * 0x11D));
        if ((b >> i) & 1) r ^= a;
    }
    return (unsigned char)r;
}

static void RSDivisor(short n, unsigned char *g)   /* degree n, g[0..n-1] */
{
    short i, j;
    unsigned char root = 1;
    memset(g, 0, n);
    g[n - 1] = 1;
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++) {
            g[j] = GMul(g[j], root);
            if (j + 1 < n) g[j] ^= g[j + 1];
        }
        root = GMul(root, 2);
    }
}

static void RSRemainder(const unsigned char *data, short len, const unsigned char *g,
                        short n, unsigned char *out)
{
    short i, j;
    memset(out, 0, n);
    for (i = 0; i < len; i++) {
        unsigned char f = data[i] ^ out[0];
        memmove(out, out + 1, n - 1);
        out[n - 1] = 0;
        for (j = 0; j < n; j++) out[j] ^= GMul(g[j], f);
    }
}

/* ---- the fixed patterns ------------------------------------------------- */

static void Set(short x, short y, Boolean dark)
{
    gMod[y][x] = dark ? 1 : 0;
    gFn[y][x] = 1;
}

static void Finder(short cx, short cy)
{
    short dx, dy;
    for (dy = -4; dy <= 4; dy++)
        for (dx = -4; dx <= 4; dx++) {
            short x = cx + dx, y = cy + dy, d;
            short ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            if (x < 0 || y < 0 || x >= gSize || y >= gSize) continue;
            d = ax > ay ? ax : ay;
            Set(x, y, d != 2 && d != 4);
        }
}

static void Alignment(short cx, short cy)
{
    short dx, dy;
    for (dy = -2; dy <= 2; dy++)
        for (dx = -2; dx <= 2; dx++) {
            short ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            Set(cx + dx, cy + dy, (ax > ay ? ax : ay) != 1);
        }
}

static void FormatBits(short mask)
{
    short data = (short)((0 << 3) | mask);   /* level M = 00 */
    long rem = data, bits;
    short i;
    for (i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    bits = ((long)data << 10 | rem) ^ 0x5412;
    for (i = 0; i <= 5; i++) Set(8, i, (bits >> i) & 1);
    Set(8, 7, (bits >> 6) & 1);
    Set(8, 8, (bits >> 7) & 1);
    Set(7, 8, (bits >> 8) & 1);
    for (i = 9; i < 15; i++) Set(14 - i, 8, (bits >> i) & 1);
    for (i = 0; i < 8; i++) Set(gSize - 1 - i, 8, (bits >> i) & 1);
    for (i = 8; i < 15; i++) Set(8, gSize - 15 + i, (bits >> i) & 1);
    Set(8, gSize - 8, true);             /* the dark module */
}

static void VersionBits(void)
{
    long rem = gVer, bits;
    short i;
    if (gVer < 7) return;
    for (i = 0; i < 12; i++) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
    bits = (long)gVer << 12 | rem;
    for (i = 0; i < 18; i++) {
        Boolean b = (bits >> i) & 1;
        short a = gSize - 11 + i % 3, c = i / 3;
        Set(a, c, b);
        Set(c, a, b);
    }
}

static void FunctionPatterns(void)
{
    short i, j, n, pos[7];
    memset(gMod, 0, sizeof gMod);
    memset(gFn, 0, sizeof gFn);
    for (i = 0; i < gSize; i++) {        /* timing */
        Set(6, i, i % 2 == 0);
        Set(i, 6, i % 2 == 0);
    }
    Finder(3, 3);
    Finder(gSize - 4, 3);
    Finder(3, gSize - 4);
    n = 0;
    if (gVer >= 2) {
        pos[n++] = 6;
        for (i = 0; i < 2 && kAlign[gVer][i]; i++) pos[n++] = kAlign[gVer][i];
        for (i = 0; i < n; i++)
            for (j = 0; j < n; j++) {
                if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0))
                    continue;            /* under a finder */
                Alignment(pos[i], pos[j]);
            }
    }
    FormatBits(0);                       /* reserves the areas; set for real later */
    VersionBits();
}

/* ---- the data, laid in the zigzag -------------------------------------- */

static void PlaceData(const unsigned char *cw, short n)
{
    long i = 0, total = (long)n * 8;
    short right, vert, j;
    for (right = gSize - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (vert = 0; vert < gSize; vert++)
            for (j = 0; j < 2; j++) {
                short x = right - j;
                Boolean upward = ((right + 1) & 2) == 0;
                short y = upward ? gSize - 1 - vert : vert;
                if (!gFn[y][x] && i < total) {
                    gMod[y][x] = (cw[i >> 3] >> (7 - (i & 7))) & 1;
                    i++;
                }
            }
    }
}

static Boolean MaskAt(short mask, short x, short y)
{
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static void ApplyMask(short mask)
{
    short x, y;
    for (y = 0; y < gSize; y++)
        for (x = 0; x < gSize; x++)
            if (!gFn[y][x] && MaskAt(mask, x, y)) gMod[y][x] ^= 1;
}

/* The standard's four penalties: runs of five or more, 2x2 blocks,
   finder-like patterns, and the balance of dark to light. */
static long Penalty(void)
{
    long p = 0, dark = 0;
    short x, y, k;
    for (k = 0; k < 2; k++)              /* rows, then columns */
        for (y = 0; y < gSize; y++) {
            short run = 0, last = -1;
            unsigned short window = 0;
            for (x = 0; x < gSize; x++) {
                short c = k ? gMod[x][y] : gMod[y][x];
                if (c == last) {
                    run++;
                    if (run == 5) p += 3;
                    else if (run > 5) p++;
                } else { run = 1; last = c; }
                window = (unsigned short)(((window << 1) | c) & 0x7FF);
                if (x >= 10 && (window == 0x05D || window == 0x5D0)) p += 40;
            }
        }
    for (y = 0; y + 1 < gSize; y++)
        for (x = 0; x + 1 < gSize; x++) {
            short c = gMod[y][x];
            if (c == gMod[y][x + 1] && c == gMod[y + 1][x] && c == gMod[y + 1][x + 1]) p += 3;
        }
    for (y = 0; y < gSize; y++)
        for (x = 0; x < gSize; x++) dark += gMod[y][x];
    {
        long total = (long)gSize * gSize;
        long dev = dark * 20 - total * 10;   /* 10 points per 5% off half dark */
        if (dev < 0) dev = -dev;
        p += ((dev + total - 1) / total - 1) * 10;
    }
    return p;
}

/* ---- the code ----------------------------------------------------------- */

static void PutBits(unsigned char *buf, long *at, long value, short n)
{
    short i;
    for (i = n - 1; i >= 0; i--) {
        if ((value >> i) & 1) buf[*at >> 3] |= (unsigned char)(0x80 >> (*at & 7));
        (*at)++;
    }
}

short QR_Make(const char *text)
{
    long len = (long)strlen(text), at = 0, cap, k;
    short v, dataCW, b, i, best = 0, n1, n2, blocks, ec, maxD;
    long bestP = -1;
    unsigned char gen[30], rem[30];
    gSize = 0;
    for (v = 1; v <= kMaxVer; v++) {     /* the smallest version that fits */
        dataCW = kTotal[v] - kEC[v] * (kB1[v] + kB2[v]);
        if (4 + (v < 10 ? 8 : 16) + len * 8 <= dataCW * 8L) break;
    }
    if (v > kMaxVer) return 0;           /* too long for a code we draw */
    gVer = v;
    gSize = 17 + 4 * v;
    cap = dataCW;
    memset(gCW, 0, sizeof gCW);
    PutBits(gCW, &at, 4, 4);             /* byte mode */
    PutBits(gCW, &at, len, v < 10 ? 8 : 16);
    for (k = 0; k < len; k++) PutBits(gCW, &at, (unsigned char)text[k], 8);
    k = cap * 8 - at;                    /* terminator, up to 4 bits */
    PutBits(gCW, &at, 0, k < 4 ? (short)k : 4);
    at = (at + 7) & ~7L;
    for (k = 0; at < cap * 8; k++) PutBits(gCW, &at, (k & 1) ? 0x11 : 0xEC, 8);

    /* error correction per block, then interleaved */
    n1 = kB1[v]; n2 = kB2[v]; blocks = n1 + n2; ec = kEC[v];
    maxD = n2 ? kD2[v] : kD1[v];
    RSDivisor(ec, gen);
    k = 0;
    for (i = 0; i < maxD; i++)           /* the data, a codeword from each block */
        for (b = 0; b < blocks; b++) {
            short dlen = b < n1 ? kD1[v] : kD2[v];
            short start = b < n1 ? b * kD1[v] : n1 * kD1[v] + (b - n1) * kD2[v];
            if (i < dlen) gAll[k++] = gCW[start + i];
        }
    {
        static unsigned char ecs[8][30];
        for (b = 0; b < blocks; b++) {
            short dlen = b < n1 ? kD1[v] : kD2[v];
            short start = b < n1 ? b * kD1[v] : n1 * kD1[v] + (b - n1) * kD2[v];
            RSRemainder(gCW + start, dlen, gen, ec, rem);
            memcpy(ecs[b], rem, ec);
        }
        for (i = 0; i < ec; i++)
            for (b = 0; b < blocks; b++) gAll[k++] = ecs[b][i];
    }

    FunctionPatterns();
    PlaceData(gAll, (short)k);
    for (i = 0; i < 8; i++) {            /* the mask with the lowest penalty */
        long p;
        ApplyMask(i);
        FormatBits(i);
        p = Penalty();
        if (bestP < 0 || p < bestP) { bestP = p; best = i; }
        ApplyMask(i);                    /* (XOR: undone) */
    }
    ApplyMask(best);
    FormatBits(best);
    return gSize;
}

Boolean QR_Dark(short x, short y)
{
    return x >= 0 && y >= 0 && x < gSize && y < gSize && gMod[y][x];
}
