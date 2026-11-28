/* Hash -> skeleton + retrieval-based assembly. All choices are pure functions of the hash. */
#include "hdj.h"
#include "gen_tables.h"
#include "sha256.h"
#include <string.h>

static const uint8_t SKEL[4][4] = {{0,1,2,3},{3,1,2,3},{2,3,0,1},{1,3,0,1}};
static const uint8_t RHYMED[4] = {0,1,0,1};  /* line type ends in level tone: A=0 B=1 C=0 D=1 */

typedef struct { uint8_t seed[29]; uint32_t ctr; uint8_t buf[32]; int n; } prng;
static uint64_t next64(prng *r) {
    uint64_t v = 0; int i;
    if (r->n + 8 > 32) {
        sha256_ctx c; uint8_t cb[4];
        cb[0] = (uint8_t)r->ctr; cb[1] = (uint8_t)(r->ctr >> 8); cb[2] = (uint8_t)(r->ctr >> 16); cb[3] = (uint8_t)(r->ctr >> 24);
        sha256_init(&c); sha256_update(&c, "HDJ-PRNG-v1", 11); sha256_update(&c, r->seed, 29); sha256_update(&c, cb, 4);
        sha256_final(&c, r->buf); r->ctr++; r->n = 0;
    }
    for (i = 0; i < 8; i++) v = v << 8 | r->buf[r->n + i];
    r->n += 8; return v;
}

static int theme_score(uint32_t lid, uint32_t bit) {
    int s = 0, i, L = T_LINE_LEN[lid]; const uint16_t *ch = &T_LINE_CH[lid * 7];
    for (i = 0; i < L; i++) s += (T_CHAR_THEME[ch[i]] & bit) != 0;
    return s > 4 ? 4 : s;
}
static uint32_t weight(int score) { return 1u + 6u * (uint32_t)score; }
static uint16_t foot(uint32_t lid) { return T_LINE_CH[lid * 7 + T_LINE_LEN[lid] - 1]; }

typedef struct { uint32_t used_line[4]; uint16_t used_foot[4]; uint32_t used_poem[4]; int nl, nf, np; } used_t;
static int line_ok(const used_t *u, uint32_t lid, int rhymed, int poem_strict, uint32_t poem) {
    int i;
    for (i = 0; i < u->nl; i++) if (u->used_line[i] == lid) return 0;
    if (rhymed) for (i = 0; i < u->nf; i++) if (u->used_foot[i] == foot(lid)) return 0;
    if (poem_strict) for (i = 0; i < u->np; i++) if (u->used_poem[i] == poem) return 0;
    return 1;
}
static void use(used_t *u, uint32_t lid, int rhymed, uint32_t poem) {
    u->used_line[u->nl++] = lid;
    if (rhymed) u->used_foot[u->nf++] = foot(lid);
    u->used_poem[u->np++] = poem;
}

/* weighted deterministic pick over a couplet list; returns index or -1 */
static long pick_couplet(prng *r, uint32_t key, const used_t *u, int ra, uint32_t bit) {
    uint32_t b = T_COUP_OFF[key], e = T_COUP_OFF[key + 1], i; uint64_t tot = 0, x;
    for (i = b; i < e; i++) {
        uint32_t la = T_COUP[4*i], lb = T_COUP[4*i+1], p = T_COUP[4*i+2];
        if (line_ok(u, la, ra, 1, p) && line_ok(u, lb, 1, 1, p)) tot += weight(theme_score(la, bit) + theme_score(lb, bit));
    }
    if (!tot) return -1;
    x = next64(r) % tot;
    for (i = b; i < e; i++) {
        uint32_t la = T_COUP[4*i], lb = T_COUP[4*i+1], p = T_COUP[4*i+2], w;
        if (!(line_ok(u, la, ra, 1, p) && line_ok(u, lb, 1, 1, p))) continue;
        w = weight(theme_score(la, bit) + theme_score(lb, bit));
        if (x < w) return (long)i;
        x -= w;
    }
    return -1;
}
static long pick_line(prng *r, uint32_t key, const used_t *u, int rhymed, int strict, uint32_t bit) {
    uint32_t b = T_POOL_OFF[key], e = T_POOL_OFF[key + 1], i; uint64_t tot = 0, x;
    for (i = b; i < e; i++) if (line_ok(u, T_POOL[i], rhymed, strict, T_LINE_POEM[T_POOL[i]])) tot += weight(theme_score(T_POOL[i], bit));
    if (!tot) return -1;
    x = next64(r) % tot;
    for (i = b; i < e; i++) {
        uint32_t w;
        if (!line_ok(u, T_POOL[i], rhymed, strict, T_LINE_POEM[T_POOL[i]])) continue;
        w = weight(theme_score(T_POOL[i], bit));
        if (x < w) return (long)T_POOL[i];
        x -= w;
    }
    return -1;
}

int hdj_generate(const uint8_t hash[32], hdj_choice *o) {
    prng r; used_t u; int L7, ne, cp, s; uint32_t bit, sel;
    memset(o, 0, sizeof *o); memset(&u, 0, sizeof u); memcpy(o->hash, hash, 32);
    /* bit layout: byte0 b7 = length, b6..5 = skeleton, b4..0 = theme key;
       bytes1-2 = 16-bit rhyme selector; bytes 3..31 = 232-bit content seed */
    L7 = hash[0] >> 7; o->len = L7 ? 7 : 5;
    o->skel = (hash[0] >> 5) & 3;
    o->theme = hash[0] & 31; bit = 1u << o->theme;
    sel = (uint32_t)hash[1] << 8 | hash[2];
    s = L7 * 4 + o->skel;
    ne = T_ELIG_OFF[s + 1] - T_ELIG_OFF[s];
    if (ne <= 0) return -1;
    o->cat = T_ELIG[T_ELIG_OFF[s] + ((sel * (uint32_t)ne) >> 16)];
    memcpy(r.seed, hash + 3, 29); r.ctr = 0; r.n = 32;
    for (cp = 0; cp < 2; cp++) {
        int ta = SKEL[o->skel][2*cp], tb = SKEL[o->skel][2*cp+1];
        uint32_t ckey = ((uint32_t)(L7 * 16 + ta * 4 + tb)) * 30 + (uint32_t)o->cat;
        long ci = pick_couplet(&r, ckey, &u, RHYMED[ta], bit);
        if (ci >= 0) {
            uint32_t la = T_COUP[4*ci], lb = T_COUP[4*ci+1], p = T_COUP[4*ci+2], j = T_COUP[4*ci+3];
            o->line[2*cp] = la; o->line[2*cp+1] = lb; o->src_poem[2*cp] = o->src_poem[2*cp+1] = p;
            o->src_pos[2*cp] = (int)j; o->src_pos[2*cp+1] = (int)j + 1;
            o->from_couplet[2*cp] = o->from_couplet[2*cp+1] = 1;
            use(&u, la, RHYMED[ta], p); use(&u, lb, 1, p);
        } else {
            int k;
            for (k = 0; k < 2; k++) {
                int t = SKEL[o->skel][2*cp+k];
                uint32_t pkey = ((uint32_t)(L7 * 4 + t)) * 31 + (uint32_t)(RHYMED[t] ? o->cat : 30);
                long li = pick_line(&r, pkey, &u, RHYMED[t], 1, bit);
                if (li < 0) { li = pick_line(&r, pkey, &u, RHYMED[t], 0, bit); o->relaxed = 1; }
                if (li < 0) { o->fallback = 1; return -2; } /* unreachable: coverage proof */
                o->line[2*cp+k] = (uint32_t)li; o->src_poem[2*cp+k] = T_LINE_POEM[li]; o->src_pos[2*cp+k] = T_LINE_POS[li];
                use(&u, (uint32_t)li, RHYMED[t], T_LINE_POEM[li]);
            }
        }
    }
    return 0;
}

static int put_utf8(char *b, uint32_t c) {
    if (c < 0x80) { b[0] = (char)c; return 1; }
    if (c < 0x800) { b[0] = (char)(0xC0 | c >> 6); b[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) { b[0] = (char)(0xE0 | c >> 12); b[1] = (char)(0x80 | ((c >> 6) & 63)); b[2] = (char)(0x80 | (c & 63)); return 3; }
    b[0] = (char)(0xF0 | c >> 18); b[1] = (char)(0x80 | ((c >> 12) & 63)); b[2] = (char)(0x80 | ((c >> 6) & 63)); b[3] = (char)(0x80 | (c & 63)); return 4;
}
void hdj_line_text(uint32_t lid, char *buf, int cap) {
    int i, n = 0, L = T_LINE_LEN[lid];
    for (i = 0; i < L && n + 5 < cap; i++) n += put_utf8(buf + n, T_CHAR_CP[T_LINE_CH[lid * 7 + i]]);
    buf[n] = 0;
}
const char *hdj_cat_name(int cat) { return (const char *)&T_CAT_STR[T_CAT_OFF[cat]]; }
const char *hdj_str(uint32_t off) { return (const char *)&T_STR[off]; }
