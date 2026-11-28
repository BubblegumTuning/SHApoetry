#ifndef HDJ_H
#define HDJ_H
#include <stdint.h>
#include <stdio.h>
/* ---- generator (gen.c) ---- */
typedef struct {
    uint8_t hash[32];
    int len;            /* 5 or 7 */
    int skel;           /* 0..3 */
    int cat;            /* level category 0..29 */
    int theme;          /* 0..31 */
    uint32_t line[4];   /* line ids */
    uint32_t src_poem[4];
    int src_pos[4];
    int from_couplet[4];/* 1 = authentic couplet (with its partner line) */
    int relaxed;        /* 1 = relaxed same-poem constraint used */
    int fallback;       /* never 1 (proved at build time); kept for audit */
} hdj_choice;
int hdj_generate(const uint8_t hash[32], hdj_choice *out);
/* UTF-8 text of a line from the table, NUL-terminated */
void hdj_line_text(uint32_t lid, char *buf, int cap);
const char *hdj_cat_name(int cat);
const char *hdj_str(uint32_t off);
/* ---- independent prosody checker (check.c) ---- */
typedef struct {
    int pass;
    int f_count, f_lexicon, f_tones, f_rhyme_cat, f_rhyme_distinct, f_unrhymed_oblique,
        f_nian, f_dui, f_no_gu_ping, f_no_isolated_ping, f_no_san_ping_wei, f_no_san_ze_wei, f_no_dup_line;
    int nfault; char faults[16][64];
    int len;
    char obs[4][8], req[4][8];
    uint32_t cp[4][8]; int rule[4][8];
    int parallel_score;  /* informational: count of couplet positions with opposite tones */
} hdj_audit;
/* lines: 4 UTF-8 strings; checks them against the claimed skeleton / category */
int hdj_check(const char *lines[4], int len, int skel, int cat, hdj_audit *a);
void hdj_emit_json(FILE *f, const hdj_audit *a, const hdj_choice *c, const char *lines[4]);
#endif
