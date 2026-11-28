# SHApoetry

Hash-deterministic classical Chinese jueju (絕句) poetry generator.
C11, libc only, no heap at runtime — a SHA-256 digest goes in, a
regulated Tang-dynasty quatrain comes out, with full audit and
provenance for every line.

## Build

    cmake -S . -B build && cmake --build build   # -> build/hdj

Flags: `-std=c11 -Wall -Wextra -Werror -pedantic`. The 16 MB generated
table unit (`src/gen_tables.c`) is compiled once at `-O0`; all data
lives in rodata. An `-O0` twin (`build/hdj-O0`) is built alongside for
the determinism check; add `-DSHAPOETRY_SANITIZE=ON` for an ASan/UBSan
build (`build/hdj-san`).

## Usage

    ./build/hdj HEX64                 poem + JSON audit for a 64-hex SHA-256
    ./build/hdj -s TEXT               hash TEXT (UTF-8) first, then generate
    ./build/hdj -i                    hash all of stdin first
    ./build/hdj --poem HEX64          poem only
    ./build/hdj --json HEX64          JSON audit only
    ./build/hdj --validate N [START]  N pseudo-random hashes; stats to stderr
    ./build/hdj --check LEN SKEL CAT L1 L2 L3 L4   checker only

Example:

    $ ./build/hdj --poem -s "SHApoetry"
    不斷清風牙底嚼，無因內殿得名銜。
    危言昔日嘗無隱，壯節今來信不凡。

## Tests

    ctest --test-dir build    # regression pins + checker negative cases

## Documentation

- `docs/jueju-form.md` — the jueju form and how the hash drives the poem
- `docs/report.md` — full engineering log (sources, algorithm, validation,
  limitations)

## Data & provenance

- Corpus: chinese-poetry/chinese-poetry @ b8594f8 (全唐诗, traditional),
  MIT — see NOTICE-chinese-poetry.txt. Poem texts are public domain.
- Rhyme lexicon: rbnyng/pingshui_rhyme @ 0d6b05a (平水韻), MIT —
  see NOTICE-pingshui_rhyme.txt.
- `prep/` holds the Python preprocessing that produced the generated
  tables; `data/` holds the intermediate TSVs and checksums.
