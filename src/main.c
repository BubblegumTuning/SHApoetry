/* shapoetry: hash-deterministic classical jueju generator (C11, libc only). */
#include "hdj.h"
#include "gen_tables.h"
#include "sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) {
    fputs("usage: hdj [--poem|--json] HEX64        poem + audit for a 64-hex SHA-256\n"
          "       hdj [--poem|--json] -s TEXT      hash TEXT (UTF-8 bytes) with SHA-256 first\n"
          "       hdj [--poem|--json] -i           hash all of stdin with SHA-256 first\n"
          "       hdj --validate N [START]         N pseudo-random hashes; all output to stdout, stats to stderr\n", stderr);
}
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int parse_hex(const char *s, uint8_t h[32]) {
    int i;
    if (strlen(s) != 64) return -1;
    for (i = 0; i < 32; i++) { int a = hexval(s[2*i]), b = hexval(s[2*i+1]); if (a < 0 || b < 0) return -1; h[i] = (uint8_t)(a << 4 | b); }
    return 0;
}

typedef struct { long n, pass, coup2, coup1, relaxed, fallback, auth_pairs, pairs; } stats_t;

/* generate, check, and print. returns 0 on perfect pass. */
static int run(const uint8_t h[32], int want_poem, int want_json, stats_t *st) {
    hdj_choice c; hdj_audit a; char buf[4][64]; const char *lines[4]; int i, rc;
    rc = hdj_generate(h, &c);
    if (rc) { fprintf(stderr, "hdj: generation failed (%d)\n", rc); return 2; }
    for (i = 0; i < 4; i++) { hdj_line_text(c.line[i], buf[i], 64); lines[i] = buf[i]; }
    hdj_check(lines, c.len, c.skel, c.cat, &a);
    if (st) {
        int nc = c.from_couplet[0] + c.from_couplet[2];
        st->n++; st->pass += a.pass; st->coup2 += nc == 2; st->coup1 += nc == 1; st->relaxed += c.relaxed; st->fallback += c.fallback;
        for (i = 0; i < 3; i++) { st->pairs++; st->auth_pairs += c.src_poem[i] == c.src_poem[i+1] && c.src_pos[i] + 1 == c.src_pos[i+1]; }
    }
    if (!a.pass) {
        fprintf(stderr, "hdj: checker rejected output (refusing to print poem)\n");
        hdj_emit_json(stderr, &a, &c, lines);
        return 3;
    }
    if (want_poem) printf("%s，%s。\n%s，%s。\n", lines[0], lines[1], lines[2], lines[3]);
    if (want_poem && want_json) putchar('\n');
    if (want_json) hdj_emit_json(stdout, &a, &c, lines);
    return 0;
}

int main(int argc, char **argv) {
    int ai = 1, want_poem = 1, want_json = 1; uint8_t h[32];
    if (ai < argc && !strcmp(argv[ai], "--poem")) { want_json = 0; ai++; }
    else if (ai < argc && !strcmp(argv[ai], "--json")) { want_poem = 0; ai++; }
    if (ai >= argc) { usage(); return 1; }
    if (!strcmp(argv[ai], "--validate")) {
        long n, start = 0, i, fails = 0; stats_t st;
        if (ai + 1 >= argc) { usage(); return 1; }
        n = strtol(argv[ai+1], NULL, 10); if (ai + 2 < argc) start = strtol(argv[ai+2], NULL, 10);
        memset(&st, 0, sizeof st);
        for (i = start; i < start + n; i++) {
            uint8_t in[20]; int k;
            memcpy(in, "HDJ-VALIDATE", 12);
            for (k = 0; k < 8; k++) in[12+k] = (uint8_t)((unsigned long)i >> (8*k));
            sha256(in, 20, h);
            if (run(h, want_poem, want_json, &st)) fails++;
        }
        fprintf(stderr, "validate: n=%ld pass=%ld fail=%ld two_authentic_couplets=%ld one=%ld relaxed=%ld fallback=%ld "
                        "authentic_adjacent_pairs=%ld/%ld\n", st.n, st.pass, fails, st.coup2, st.coup1, st.relaxed, st.fallback, st.auth_pairs, st.pairs);
        return fails ? 3 : 0;
    }
    if (!strcmp(argv[ai], "--check")) {   /* --check LEN SKEL CAT L1 L2 L3 L4 : run checker only */
        hdj_audit a; const char *ls[4]; int i, ok;
        if (ai + 7 >= argc) { usage(); return 1; }
        for (i = 0; i < 4; i++) ls[i] = argv[ai + 4 + i];
        ok = hdj_check(ls, atoi(argv[ai+1]), atoi(argv[ai+2]), atoi(argv[ai+3]), &a);
        printf("%s", ok ? "PASS" : "FAIL");
        for (i = 0; i < a.nfault; i++) printf(" %s", a.faults[i]);
        putchar('\n');
        return ok ? 0 : 3;
    }
    if (!strcmp(argv[ai], "-s")) {
        if (ai + 1 >= argc) { usage(); return 1; }
        sha256(argv[ai+1], strlen(argv[ai+1]), h);
    } else if (!strcmp(argv[ai], "-i")) {
        sha256_ctx c; char b[4096]; size_t r;
        sha256_init(&c);
        while ((r = fread(b, 1, sizeof b, stdin)) > 0) sha256_update(&c, b, r);
        sha256_final(&c, h);
    } else if (parse_hex(argv[ai], h)) { fputs("hdj: expected 64 hex digits\n", stderr); return 1; }
    return run(h, want_poem, want_json, NULL);
}
