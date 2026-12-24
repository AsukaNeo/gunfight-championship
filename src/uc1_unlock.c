/**
 * Unlock everything ([game] unlock_all, on unless set to 0).
 *
 * The single-player ladders unlock one another as they are played (DM opens
 * CTF after two matches, CTF opens Double Domination, that opens Bombing
 * Run), and Survival, the final match, opens only once all four are won. The
 * game has no switch for this: its "Unlock" cheat only toggles a developer
 * menu lock that is already off, and WinAll marks every ladder finished.
 *
 * So three bytes of the game's own script change, in copies of the player's
 * files made here and laid over the game folder like a mod (the game's own
 * files are never touched, and nothing of the game ships with the port):
 *   LadderProfile.BuildLadder  "bLocked = true" -> false: a new profile's
 *                              ladders all start open (common.lin);
 *   MenuLadder.Initialize      "if (!Ladders[i].bLocked) Unlock(i)" and
 *                              "if (WonAllLadders()) Unlock(Survival)": each
 *                              JumpIfNot is pointed at the start of its own
 *                              body, so the body runs either way and older
 *                              profiles show every ladder and Survival too
 *                              (MenuLevel.lin).
 * The same script is in XBoxGame.umd, which is patched as well for whatever
 * loads from it. The menus run the copies in the .lin files, the levels'
 * pre-linked load streams: zlib chunks, each behind its uncompressed and
 * compressed sizes. A chunk that changes is written back as stored (not
 * compressed) deflate, which any zlib reads, so only an inflater is needed
 * here, and it is this file's own.
 *
 * Each change is found by its surrounding bytes and made only where they
 * match exactly once; the copies are rebuilt when the game's files change.
 */

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- inflate (RFC 1951), enough for the game's zlib chunks ------------- */

typedef struct {
    const uint8_t *in, *in_end;
    uint32_t bits;
    int nbits;
    uint8_t *out;
    size_t len, cap;
    int err;
} Inf;

typedef struct { uint16_t count[16], sym[288]; } Huff;

static uint32_t inf_bits(Inf *s, int n)
{
    uint32_t v;
    while (s->nbits < n) {
        if (s->in >= s->in_end) { s->err = 1; return 0; }
        s->bits |= (uint32_t)*s->in++ << s->nbits;
        s->nbits += 8;
    }
    v = s->bits & ((1u << n) - 1);
    s->bits >>= n;
    s->nbits -= n;
    return v;
}

static void huff_build(Huff *h, const uint8_t *lens, int n)
{
    uint16_t offs[16];
    int i, sum = 0;
    memset(h->count, 0, sizeof h->count);
    for (i = 0; i < n; i++) h->count[lens[i]]++;
    h->count[0] = 0;
    for (i = 0; i < 16; i++) { offs[i] = (uint16_t)sum; sum += h->count[i]; }
    for (i = 0; i < n; i++) if (lens[i]) h->sym[offs[lens[i]]++] = (uint16_t)i;
}

static int huff_decode(Inf *s, const Huff *h)
{
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len < 16; len++) {
        code |= (int)inf_bits(s, 1);
        if (s->err) return -1;
        if (code - h->count[len] < first)
            return h->sym[index + (code - first)];
        index += h->count[len];
        first += h->count[len];
        first <<= 1;
        code <<= 1;
    }
    s->err = 1;
    return -1;
}

static void inf_put(Inf *s, uint8_t b)
{
    if (s->len >= s->cap) { s->err = 1; return; }
    s->out[s->len++] = b;
}

static const uint16_t k_lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
    35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const uint8_t k_lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const uint16_t k_dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,
    257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const uint8_t k_dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

static void inf_codes(Inf *s, const Huff *lit, const Huff *dist)
{
    for (;;) {
        int sym = huff_decode(s, lit);
        if (s->err) return;
        if (sym < 256) { inf_put(s, (uint8_t)sym); if (s->err) return; continue; }
        if (sym == 256) return;
        sym -= 257;
        if (sym >= 29) { s->err = 1; return; }
        {
            size_t n = k_lbase[sym] + inf_bits(s, k_lext[sym]), d;
            int ds = huff_decode(s, dist);
            if (s->err || ds < 0 || ds >= 30) { s->err = 1; return; }
            d = k_dbase[ds] + inf_bits(s, k_dext[ds]);
            if (s->err || d > s->len) { s->err = 1; return; }
            while (n--) { inf_put(s, s->out[s->len - d]); if (s->err) return; }
        }
    }
}

/* zlib stream in, bytes out: the length, or -1. */
static long zinflate(const uint8_t *in, size_t n, uint8_t *out, size_t cap)
{
    static const uint8_t order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    Inf s;
    int last;
    if (n < 2 || (in[0] & 0x0F) != 8 || ((in[0] << 8) | in[1]) % 31)
        return -1;
    memset(&s, 0, sizeof s);
    s.in = in + 2; s.in_end = in + n; s.out = out; s.cap = cap;
    do {
        int type;
        last = (int)inf_bits(&s, 1);
        type = (int)inf_bits(&s, 2);
        if (s.err) return -1;
        if (type == 0) {
            uint32_t len, nlen;
            s.bits = 0; s.nbits = 0;                    /* to a byte boundary */
            if (s.in_end - s.in < 4) return -1;
            len = s.in[0] | (s.in[1] << 8);
            nlen = s.in[2] | (s.in[3] << 8);
            s.in += 4;
            if ((len ^ 0xFFFF) != nlen || (size_t)(s.in_end - s.in) < len
                    || s.len + len > s.cap)
                return -1;
            memcpy(s.out + s.len, s.in, len);
            s.len += len; s.in += len;
        } else if (type == 1 || type == 2) {
            Huff lit, dist;
            uint8_t lens[320];
            int i;
            if (type == 1) {
                for (i = 0; i < 144; i++) lens[i] = 8;
                for (; i < 256; i++) lens[i] = 9;
                for (; i < 280; i++) lens[i] = 7;
                for (; i < 288; i++) lens[i] = 8;
                huff_build(&lit, lens, 288);
                for (i = 0; i < 30; i++) lens[i] = 5;
                huff_build(&dist, lens, 30);
            } else {
                int hlit = (int)inf_bits(&s, 5) + 257, hdist = (int)inf_bits(&s, 5) + 1;
                int hclen = (int)inf_bits(&s, 4) + 4, k = 0;
                uint8_t cl[19] = { 0 };
                Huff ch;
                for (i = 0; i < hclen; i++) cl[order[i]] = (uint8_t)inf_bits(&s, 3);
                huff_build(&ch, cl, 19);
                while (k < hlit + hdist && !s.err) {
                    int sym = huff_decode(&s, &ch), rep = 0;
                    uint8_t v = 0;
                    if (sym < 0) return -1;
                    if (sym < 16) { lens[k++] = (uint8_t)sym; continue; }
                    if (sym == 16) { if (!k) return -1; v = lens[k - 1]; rep = 3 + (int)inf_bits(&s, 2); }
                    else if (sym == 17) rep = 3 + (int)inf_bits(&s, 3);
                    else rep = 11 + (int)inf_bits(&s, 7);
                    if (k + rep > hlit + hdist) return -1;
                    while (rep--) lens[k++] = v;
                }
                if (s.err) return -1;
                huff_build(&lit, lens, hlit);
                huff_build(&dist, lens + hlit, hdist);
            }
            inf_codes(&s, &lit, &dist);
        } else {
            return -1;
        }
        if (s.err) return -1;
    } while (!last);
    return (long)s.len;
}

static uint32_t adler32(const uint8_t *p, size_t n)
{
    uint32_t a = 1, b = 0;
    while (n--) { a = (a + *p++) % 65521; b = (b + a) % 65521; }
    return (b << 16) | a;
}

/* Stored deflate in a zlib wrapper; out holds n + 6 + 5 per 64 KB. */
static size_t zstore(const uint8_t *in, size_t n, uint8_t *out)
{
    size_t o = 0, at = 0;
    uint32_t ad = adler32(in, n);
    out[o++] = 0x78; out[o++] = 0x01;
    do {
        size_t len = n - at > 65535 ? 65535 : n - at;
        out[o++] = at + len == n ? 1 : 0;
        out[o++] = (uint8_t)len; out[o++] = (uint8_t)(len >> 8);
        out[o++] = (uint8_t)~len; out[o++] = (uint8_t)(~len >> 8);
        memcpy(out + o, in + at, len);
        o += len; at += len;
    } while (at < n);
    out[o++] = (uint8_t)(ad >> 24); out[o++] = (uint8_t)(ad >> 16);
    out[o++] = (uint8_t)(ad >> 8); out[o++] = (uint8_t)ad;
    return o;
}

/* ---- the changes -------------------------------------------------------- */

static const struct { const char *find; int at; uint8_t was, now; } s_changes[] = {
    /* BuildLadder: bLocked = true; bJustUnlocked = false; bJustCompleted = false */
    { "142d015e0d27 142d01511528 142d01501528", 5, 0x27, 0x28 },
    /* Initialize: if (!GProfile.Ladders[i].bLocked) -> body at 0x1E2 */
    { "07ed01 81191a0002190101050010", 1, 0xED, 0xE2 },
    /* Initialize: if (GProfile.WonAllLadders()) -> body at 0x209 */
    { "075902 1901010600041b510316", 1, 0x59, 0x09 },
};

/* Make every change whose bytes are in buf exactly once. */
static int apply_changes(uint8_t *buf, size_t n)
{
    size_t i;
    int made = 0;
    for (i = 0; i < sizeof s_changes / sizeof s_changes[0]; i++) {
        uint8_t pat[64];
        size_t pl = 0, k, hits = 0, where = 0;
        const char *h = s_changes[i].find;
        while (*h && pl < sizeof pat) {
            unsigned v;
            if (*h == ' ') { h++; continue; }
            sscanf(h, "%2x", &v);
            pat[pl++] = (uint8_t)v;
            h += 2;
        }
        for (k = 0; k + pl <= n && hits < 2; k++)
            if (buf[k] == pat[0] && !memcmp(buf + k, pat, pl)) {
                hits++;
                where = k;
            }
        if (hits == 1 && buf[where + s_changes[i].at] == s_changes[i].was) {
            buf[where + s_changes[i].at] = s_changes[i].now;
            made++;
        }
    }
    return made;
}

static uint8_t *read_all(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b = NULL;
    long len;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (len = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0
            && (b = (uint8_t *)malloc((size_t)len)) != NULL
            && fread(b, 1, (size_t)len, f) != (size_t)len) {
        free(b);
        b = NULL;
    }
    fclose(f);
    if (b) *n = (size_t)len;
    return b;
}

static int write_all(const char *path, const uint8_t *b, size_t n)
{
    FILE *f = fopen(path, "wb");
    size_t done = 0;
    if (!f) return 0;
    done = fwrite(b, 1, n, f);
    if (fclose(f) != 0 || done != n) {
        DeleteFileA(path);
        return 0;
    }
    return 1;
}

/* A .lin: [u32 size][u32 packed][zlib] ... Patched as one stream, so a
 * change across two chunks is found; changed chunks are stored. */
static uint8_t *patch_lin(const uint8_t *d, size_t n, size_t *out_n, int *made)
{
    size_t o = 0, total = 0, nch = 0, i, at;
    uint8_t *raw, *orig, *out;
    size_t *coff = NULL, *craw = NULL;

    while (o + 8 <= n) {
        uint32_t u = *(const uint32_t *)(d + o), c = *(const uint32_t *)(d + o + 4);
        if (!c || o + 8 + c > n) break;
        total += u; nch++; o += 8 + (size_t)c;
    }
    if (!nch || o != n) return NULL;
    raw = (uint8_t *)malloc(total);
    orig = (uint8_t *)malloc(total);
    coff = (size_t *)malloc(nch * sizeof *coff);
    craw = (size_t *)malloc(nch * sizeof *craw);
    if (!raw || !orig || !coff || !craw) goto fail;
    for (o = 0, at = 0, i = 0; i < nch; i++) {
        uint32_t u = *(const uint32_t *)(d + o), c = *(const uint32_t *)(d + o + 4);
        if (zinflate(d + o + 8, c, raw + at, u) != (long)u) goto fail;
        coff[i] = o; craw[i] = at;
        at += u; o += 8 + (size_t)c;
    }
    memcpy(orig, raw, total);
    *made = apply_changes(raw, total);
    if (!*made) goto fail;
    out = (uint8_t *)malloc(n + total + total / 65535 * 5 + nch * 16 + 64);
    if (!out) goto fail;
    for (o = 0, i = 0; i < nch; i++) {
        uint32_t u = *(const uint32_t *)(d + coff[i]), c = *(const uint32_t *)(d + coff[i] + 4);
        if (memcmp(raw + craw[i], orig + craw[i], u)) {
            size_t z = zstore(raw + craw[i], u, out + o + 8);
            *(uint32_t *)(out + o) = u;
            *(uint32_t *)(out + o + 4) = (uint32_t)z;
            o += 8 + z;
        } else {
            memcpy(out + o, d + coff[i], 8 + (size_t)c);
            o += 8 + (size_t)c;
        }
    }
    free(raw); free(orig); free(coff); free(craw);
    *out_n = o;
    return out;
fail:
    free(raw); free(orig); free(coff); free(craw);
    return NULL;
}

/* game\System\<name> -> <dir>\System\<name>, changed; 1 when the copy is there. */
static int make_copy(const char *game_dir, const char *dir, const char *name, int lin)
{
    char src[MAX_PATH], dst[MAX_PATH], stamp_path[MAX_PATH], stamp[128], have[128] = "";
    WIN32_FILE_ATTRIBUTE_DATA a;
    uint8_t *d, *out = NULL;
    size_t n = 0, out_n = 0;
    int made = 0;
    FILE *f;

    snprintf(src, sizeof src, "%s\\System\\%s", game_dir, name);
    snprintf(dst, sizeof dst, "%s\\System\\%s", dir, name);
    snprintf(stamp_path, sizeof stamp_path, "%s\\%s.source", dir, name);
    if (!GetFileAttributesExA(src, GetFileExInfoStandard, &a))
        return 0;
    snprintf(stamp, sizeof stamp, "v1 %lu %lu %lu %lu", a.nFileSizeHigh, a.nFileSizeLow,
             a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime);
    if ((f = fopen(stamp_path, "r")) != NULL) {
        if (!fgets(have, sizeof have, f)) have[0] = 0;
        fclose(f);
    }
    if (!strcmp(have, stamp))
        return GetFileAttributesA(dst) != INVALID_FILE_ATTRIBUTES;
    DeleteFileA(dst);
    if (!(d = read_all(src, &n))) {
        fprintf(stderr, "[BOOT] unlock all: could not read %s\n", src);
        return 0;
    }
    if (lin) {
        out = patch_lin(d, n, &out_n, &made);
        free(d);
    } else {
        made = apply_changes(d, n);
        out = d; out_n = n;
    }
    if (out && made && write_all(dst, out, out_n)) {
        fprintf(stderr, "[BOOT] unlock all: %s, %d change%s\n", name, made, made == 1 ? "" : "s");
    } else {
        fprintf(stderr, "[BOOT] unlock all: %s left as it is\n", name);
        made = 0;
    }
    free(out);
    /* Stamped either way, so a file with nothing to change isn't read again. */
    if ((f = fopen(stamp_path, "w")) != NULL) {
        fputs(stamp, f);
        fclose(f);
    }
    return made > 0;
}

void uc1_unlock_all(const char *game_dir, const char *cache_root, const char *ini)
{
    char dir[MAX_PATH], sys[MAX_PATH], list[4096];
    const char *mods = getenv("RECOMP_MODS"), *env = getenv("UC1_UNLOCK_ALL");
    int any = 0;

    if (env ? !strcmp(env, "0") : !GetPrivateProfileIntA("game", "unlock_all", 1, ini))
        return;
    if (!cache_root || !*cache_root || !game_dir || !*game_dir)
        return;
    snprintf(dir, sizeof dir, "%s\\unlock_all", cache_root);
    snprintf(sys, sizeof sys, "%s\\System", dir);
    CreateDirectoryA(cache_root, NULL);
    CreateDirectoryA(dir, NULL);
    CreateDirectoryA(sys, NULL);
    any |= make_copy(game_dir, dir, "MenuLevel.lin", 1);
    any |= make_copy(game_dir, dir, "common.lin", 1);
    any |= make_copy(game_dir, dir, "XBoxGame.umd", 0);
    if (!any)
        return;
    /* Last, so a mod of the player's own with these files wins. */
    snprintf(list, sizeof list, "%s%s%s", mods && *mods ? mods : "", mods && *mods ? ";" : "", dir);
    _putenv_s("RECOMP_MODS", list);
    fprintf(stderr, "[BOOT] unlock all: on\n");
}

#ifdef UC1_UNLOCK_TEST
/* cl /DUC1_UNLOCK_TEST uc1_unlock.c: inflate every chunk of a .lin and
 * write the stream, for comparing with another zlib. */
int main(int argc, char **argv)
{
    size_t n = 0, o = 0, at = 0;
    uint8_t *d = read_all(argv[1], &n), *raw = (uint8_t *)malloc(64 << 20);
    FILE *f;
    while (o + 8 <= n) {
        uint32_t u = *(uint32_t *)(d + o), c = *(uint32_t *)(d + o + 4);
        if (zinflate(d + o + 8, c, raw + at, u) != (long)u) { printf("bad chunk at %zu\n", o); return 1; }
        at += u; o += 8 + c;
    }
    f = fopen(argv[2], "wb"); fwrite(raw, 1, at, f); fclose(f);
    {   /* and a stored round trip */
        uint8_t *z = (uint8_t *)malloc(at + at / 65535 * 5 + 64), *back = (uint8_t *)malloc(at);
        size_t zn = zstore(raw, at, z);
        printf("inflated %zu bytes; stored round trip %s\n", at,
               zinflate(z, zn, back, at) == (long)at && !memcmp(back, raw, at) ? "ok" : "BAD");
    }
    return 0;
}
#endif
