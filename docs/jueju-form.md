# The jueju form and how the hash drives the poem

## What is a jueju?

The jueju (絕句, "cut-off verse"; English: quatrain) is a fixed form of
regulated verse (近體詩) that flourished in the Tang dynasty. Each poem
has exactly four lines, uniformly five characters (五言, wuyan) or seven
characters (七言, qiyan) per line. The form is governed by three rules:

1. **Tonal pattern.** Each character classically carries one of two
   tone categories, level (平, *ping*) and oblique (仄, *ze*), and every
   line must follow one of four canonical tone schemas. The four line
   types for five-character verse are:

       A  仄仄平平仄      B  平平仄仄平
       C  平平平仄仄      D  仄仄仄平平

   Seven-character lines prepend the opposite two-tone pair. A poem
   stacks the four types in one of eight skeleton orders (four
   skeletons per line length, distinguished by whether the first line
   carries a rhyme and by the tone of its second character — the
   平起/仄起 distinction).

2. **Rhyme.** Lines 2 and 4 must rhyme (optionally line 1 as well);
   line 3 never rhymes. Rhyme is judged by the Pingshui rhyme
   categories (平水韻), the codification used for examination poetry —
   here the level-tone (平聲) categories only.

3. **Parallelism.** In the eight-line regulated form (律詩) the middle
   couplets are parallel; in the quatrain parallelism is customary but
   not mandatory.

SHApoetry composes strictly within rules 1 and 2: every emitted line is
verified character-by-character against the required tone pattern and
the rhyme category before the poem is printed. If the checker rejects
the assembly, nothing is printed.

## How the hash drives the poem

From the SHA-256 digest bytes (MSB-first):

- `h[0]` bit 7 — line length (0 = five-char, 1 = seven-char)
- `h[0]` bits 6–5 — skeleton 0..3 within the length
- `h[0]` bits 4–0 — theme key
- `h[1..2]` — rhyme-category selector

Lines are retrieved from an index of 147,337 tone-valid Tang lines
(authentic couplets preferred), so every output is an assembly of real
poetry, deterministically addressed by the hash. The same digest always
yields the same poem.

The full bit layout and generation algorithm are documented in the source
(`src/gen.c`).
