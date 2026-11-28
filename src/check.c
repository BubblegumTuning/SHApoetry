/* Independent rule-based prosody checker. Shares only the lexicon tables
   (T_CHAR_*) with the generator; templates and rules are re-stated here. */
#include "hdj.h"
#include "gen_tables.h"
#include <string.h>

/* Tone matrices T in {P,Z,A}: A = flexible (1-3-5 rule). Index [len7][line type]. */
static const char *TPL[2][4] = {
    {"AZAPZ", "APAZP", "APAZZ", "AZAPP"},              /* 5: 仄仄平平仄 平平仄仄平 平平平仄仄 仄仄仄平平 */
    {"APAZAPZ", "AZAPAZP", "AZAPAZZ", "APAZAPP"}};     /* 7: 平平仄仄平平仄 仄仄平平仄仄平 仄仄平平平仄仄 平平仄仄仄平平 */
/* Quatrain skeletons, written as line-type letters (A..D index into TPL). */
static const char *SKL[4] = {"ABCD", "DBCD", "CDAB", "BDAB"};

static int dec_utf8(const char *s, uint32_t *out, int max) {
    const unsigned char *p = (const unsigned char *)s; int n = 0;
    while (*p) {
        uint32_t c; int k;
        if (*p < 0x80) { c = *p; k = 0; } else if ((*p & 0xE0) == 0xC0) { c = *p & 31u; k = 1; }
        else if ((*p & 0xF0) == 0xE0) { c = *p & 15u; k = 2; } else if ((*p & 0xF8) == 0xF0) { c = *p & 7u; k = 3; } else return -1;
        p++;
        while (k--) { if ((*p & 0xC0) != 0x80) return -1; c = c << 6 | (*p++ & 63u); }
        if (n >= max) return -1;
        out[n++] = c;
    }
    return n;
}
static long lookup(uint32_t cp) {
    long lo = 0, hi = (long)T_NCHAR - 1;
    while (lo <= hi) { long m = (lo + hi) / 2; if (T_CHAR_CP[m] == cp) return m; if (T_CHAR_CP[m] < cp) lo = m + 1; else hi = m - 1; }
    return -1;
}
static void fault(hdj_audit *a, const char *msg, int line) {
    if (a->nfault < 16) { snprintf(a->faults[a->nfault], 64, "%s@line%d", msg, line + 1); a->nfault++; }
}

int hdj_check(const char *lines[4], int len, int skel, int cat, hdj_audit *a) {
    int i, j, L7 = len == 7; long id[4][8]; uint32_t feet[4]; int nfeet = 0;
    memset(a, 0, sizeof *a); a->len = len;
    a->f_count = a->f_lexicon = a->f_tones = a->f_rhyme_cat = a->f_rhyme_distinct = a->f_unrhymed_oblique =
    a->f_nian = a->f_dui = a->f_no_gu_ping = a->f_no_isolated_ping = a->f_no_san_ping_wei = a->f_no_san_ze_wei = a->f_no_dup_line = 1;
    if ((len != 5 && len != 7) || skel < 0 || skel > 3 || cat < 0 || cat >= 30) { a->f_count = 0; fault(a, "bad-claim", 0); return 0; }
    for (i = 0; i < 4; i++) {
        uint32_t cps[16]; int n = dec_utf8(lines[i], cps, 16);
        const char *tp = TPL[L7][SKL[skel][i] - 'A'];
        if (n != len) { a->f_count = 0; fault(a, "char-count", i); a->pass = 0; return 0; }
        for (j = 0; j < len; j++) {
            a->cp[i][j] = cps[j]; id[i][j] = lookup(cps[j]);
            a->req[i][j] = tp[j];
            if (id[i][j] < 0 || T_CHAR_TONE[id[i][j]] > 1) { a->f_lexicon = 0; a->obs[i][j] = '?'; a->rule[i][j] = 3; fault(a, "unknown-or-unresolved-tone", i); continue; }
            a->obs[i][j] = T_CHAR_TONE[id[i][j]] ? 'Z' : 'P'; a->rule[i][j] = T_CHAR_RULE[id[i][j]];
            if (tp[j] != 'A' && tp[j] != a->obs[i][j]) { a->f_tones = 0; fault(a, "tone-mismatch", i); }
        }
        if (!a->f_lexicon) continue;
        /* faults */
        for (j = 1; j < len - 1; j++)
            if (a->obs[i][j] == 'P' && a->obs[i][j-1] == 'Z' && a->obs[i][j+1] == 'Z') {
                a->f_no_isolated_ping = 0; fault(a, "isolated-level", i);
                if (a->obs[i][len-1] == 'P') { a->f_no_gu_ping = 0; fault(a, "gu-ping", i); }
            }
        if (a->obs[i][len-1] == a->obs[i][len-2] && a->obs[i][len-2] == a->obs[i][len-3]) {
            if (a->obs[i][len-1] == 'P') { a->f_no_san_ping_wei = 0; fault(a, "san-ping-wei", i); }
            else { a->f_no_san_ze_wei = 0; fault(a, "san-ze-wei", i); }
        }
        /* rhyme: lines whose template ends in P must rhyme in the claimed level category */
        if (tp[len-1] == 'P') {
            if (!((T_CHAR_LVL[id[i][len-1]] >> cat) & 1u)) { a->f_rhyme_cat = 0; fault(a, "rhyme-category", i); }
            for (j = 0; j < nfeet; j++) if (feet[j] == cps[len-1]) { a->f_rhyme_distinct = 0; fault(a, "repeated-rhyme-char", i); }
            feet[nfeet++] = cps[len-1];
        } else if (a->obs[i][len-1] != 'Z') { a->f_unrhymed_oblique = 0; fault(a, "unrhymed-line-not-oblique", i); }
        for (j = 0; j < i; j++) if (!strcmp(lines[i], lines[j])) { a->f_no_dup_line = 0; fault(a, "duplicate-line", i); }
    }
    if (nfeet != (skel & 1 ? 3 : 2)) { a->f_rhyme_cat = 0; fault(a, "rhyme-foot-count", 0); }
    if (a->f_lexicon) {
        /* dui: within couplets, strict positions (2,4[,6]) opposite; nian: line2/line3 strict positions equal */
        for (j = 1; j < len - 1; j += 2) {
            if (a->obs[0][j] == a->obs[1][j] || a->obs[2][j] == a->obs[3][j]) { a->f_dui = 0; fault(a, "dui", 0); }
            if (a->obs[1][j] != a->obs[2][j]) { a->f_nian = 0; fault(a, "nian", 1); }
        }
        for (i = 0; i < 4; i += 2) for (j = 0; j < len; j++) a->parallel_score += a->obs[i][j] != a->obs[i+1][j];
    }
    a->pass = a->f_count && a->f_lexicon && a->f_tones && a->f_rhyme_cat && a->f_rhyme_distinct && a->f_unrhymed_oblique &&
              a->f_nian && a->f_dui && a->f_no_gu_ping && a->f_no_isolated_ping && a->f_no_san_ping_wei && a->f_no_san_ze_wei && a->f_no_dup_line;
    return a->pass;
}

static void jstr(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { fputc('\\', f); fputc(c, f); }
        else if (c < 0x20) fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}
static const char *SKNAME[2][4] = {
    {"仄起首句不入韻", "仄起首句入韻", "平起首句不入韻", "平起首句入韻"},
    {"平起首句不入韻", "平起首句入韻", "仄起首句不入韻", "仄起首句入韻"}};
static const char *RULE[4] = {"single-reading", "polyphone-corpus-prior", "unresolved", "unknown"};
void hdj_emit_json(FILE *f, const hdj_audit *a, const hdj_choice *c, const char *lines[4]) {
    int i, j, L7 = c->len == 7;
    fprintf(f, "{\"version\":\"shapoetry 1.0\",\"hash\":\"");
    for (i = 0; i < 32; i++) fprintf(f, "%02x", c->hash[i]);
    fprintf(f, "\",\"seed\":\"");
    for (i = 3; i < 32; i++) fprintf(f, "%02x", c->hash[i]);
    fprintf(f, "\",\"bits\":{\"length_bit\":%d,\"skeleton_bits\":%d,\"theme_bits\":%d,\"rhyme_selector\":%u},",
            c->hash[0] >> 7, (c->hash[0] >> 5) & 3, c->hash[0] & 31, (unsigned)(c->hash[1] << 8 | c->hash[2]));
    fprintf(f, "\"line_length\":%d,\"pattern_id\":\"%s-%d\",\"pattern_name\":", c->len, L7 ? "qiyan" : "wuyan", c->skel);
    jstr(f, SKNAME[L7][c->skel]);
    fprintf(f, ",\"rhyme_category\":{\"id\":%d,\"name\":", c->cat); jstr(f, hdj_cat_name(c->cat));
    fprintf(f, "},\"theme_key\":\"");
    { char b[8]; uint32_t k = T_THEME_KEY[c->theme]; b[0] = (char)(0xE0 | k >> 12); b[1] = (char)(0x80 | ((k >> 6) & 63)); b[2] = (char)(0x80 | (k & 63)); b[3] = 0; fputs(b, f); }
    fprintf(f, "\",\"lines\":[");
    for (i = 0; i < 4; i++) {
        uint32_t p = c->src_poem[i];
        fprintf(f, "%s{\"text\":", i ? "," : ""); jstr(f, lines[i]);
        fprintf(f, ",\"required\":\"%.*s\",\"observed\":\"%.*s\",\"tone_rules\":[", c->len, a->req[i], c->len, a->obs[i]);
        for (j = 0; j < c->len; j++) fprintf(f, "%s\"%s\"", j ? "," : "", RULE[a->rule[i][j]]);
        fprintf(f, "],\"provenance\":{\"mode\":\"%s\",\"author\":", c->from_couplet[i] ? "retrieval:authentic-couplet" : "retrieval:single-line");
        jstr(f, hdj_str(T_POEM_STR[3*p])); fprintf(f, ",\"title\":"); jstr(f, hdj_str(T_POEM_STR[3*p+1]));
        fprintf(f, ",\"file\":"); jstr(f, hdj_str(T_POEM_STR[3*p+2]));
        fprintf(f, ",\"line_in_poem\":%d}}", c->src_pos[i] + 1);
    }
    fprintf(f, "],\"rhyme_feet\":[");
    for (i = 0, j = 0; i < 4; i++) if (a->req[i][c->len - 1] == 'P') {
        char b[8]; uint32_t k = a->cp[i][c->len - 1]; int n = 0;
        if (k < 0x10000) { b[0] = (char)(0xE0 | k >> 12); b[1] = (char)(0x80 | ((k >> 6) & 63)); b[2] = (char)(0x80 | (k & 63)); n = 3; }
        else { b[0] = (char)(0xF0 | k >> 18); b[1] = (char)(0x80 | ((k >> 12) & 63)); b[2] = (char)(0x80 | ((k >> 6) & 63)); b[3] = (char)(0x80 | (k & 63)); n = 4; }
        b[n] = 0;
        fprintf(f, "%s{\"line\":%d,\"char\":\"%s\",\"category_match\":%s}", j++ ? "," : "", i + 1, b, a->f_rhyme_cat ? "true" : "false");
    }
    fprintf(f, "],\"compliance\":{\"char_count\":%s,\"lexicon_resolved\":%s,\"tone_pattern\":%s,\"rhyme_same_level_category\":%s,"
               "\"rhyme_chars_distinct\":%s,\"unrhymed_lines_oblique\":%s,\"nian\":%s,\"dui\":%s,\"no_gu_ping\":%s,"
               "\"no_isolated_level\":%s,\"no_san_ping_wei\":%s,\"no_san_ze_wei\":%s,\"no_duplicate_line\":%s,\"perfect\":%s},",
            a->f_count ? "true" : "false", a->f_lexicon ? "true" : "false", a->f_tones ? "true" : "false", a->f_rhyme_cat ? "true" : "false",
            a->f_rhyme_distinct ? "true" : "false", a->f_unrhymed_oblique ? "true" : "false", a->f_nian ? "true" : "false", a->f_dui ? "true" : "false",
            a->f_no_gu_ping ? "true" : "false", a->f_no_isolated_ping ? "true" : "false", a->f_no_san_ping_wei ? "true" : "false",
            a->f_no_san_ze_wei ? "true" : "false", a->f_no_dup_line ? "true" : "false", a->pass ? "true" : "false");
    fprintf(f, "\"faults\":[");
    for (i = 0; i < a->nfault; i++) { if (i) fputc(',', f); jstr(f, a->faults[i]); }
    fprintf(f, "],\"tonal_opposition_score\":%d,\"generation\":{\"mode\":\"%s\",\"relaxed_same_poem_rule\":%s,\"fallback_used\":%s}}\n",
            a->parallel_score, c->from_couplet[0] && c->from_couplet[2] ? "retrieval (two authentic couplets)" : "retrieval",
            c->relaxed ? "true" : "false", c->fallback ? "true" : "false");
}
