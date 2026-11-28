#!/usr/bin/env python3
"""Stage 1: parse pinned lexicon + corpus, resolve polyphonic tones by corpus
frequency priors, write data/lexicon.tsv and data/lines.tsv (deterministic)."""
import json, glob, re, collections, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, 'data')
LEX = os.path.join(D, 'psr/pingshui_rhyme/data/organized_ping_ze_rhyme_dict.json')
CORP = os.path.join(D, 'cp/全唐诗')
def is_han(ch):
    o = ord(ch); return 0x3400 <= o <= 0x9FFF or 0x20000 <= o <= 0x2FFFF or 0xF900 <= o <= 0xFAFF

# ---- lexicon ----
lx = json.load(open(LEX, encoding='utf-8'))
cat_names = []          # 106 categories in source order; first 30 are level
cat_tone = []
char_cats = collections.defaultdict(list)
for tone in ('ping', 'ze'):
    for sec, groups in lx[tone].items():
        for cname, strs in groups.items():
            ci = len(cat_names); cat_names.append(cname); cat_tone.append('P' if tone == 'ping' else 'Z')
            for s in strs:
                for ch in s:
                    if is_han(ch) and ci not in char_cats[ch]:
                        char_cats[ch].append(ci)
assert len(cat_names) == 106 and cat_tone[:30] == ['P'] * 30 and 'P' not in cat_tone[30:]
def lex_tones(ch):
    return {cat_tone[c] for c in char_cats.get(ch, [])}

# ---- corpus ----
files = sorted(glob.glob(os.path.join(CORP, 'poet.tang.*.json')), key=lambda f: int(f.split('.')[-2]))
STRIP = re.compile(r'[（(〔\[【{｛][^）)〕\]】}｝]*[）)〕\]】}｝]')
SPLIT = re.compile(r'[，。？！；：、,.?!;:]')
poems = []   # (pid, author, title, [lines])
nraw = 0
for f in files:
    for p in json.load(open(f, encoding='utf-8')):
        nraw += 1
        text = STRIP.sub('', ''.join(p.get('paragraphs', [])))
        segs = [s.strip() for s in SPLIT.split(text) if s.strip()]
        if len(segs) not in (4, 8): continue
        L = len(segs[0])
        if L not in (5, 7) or any(len(s) != L for s in segs): continue
        if not all(is_han(c) for s in segs for c in s): continue
        poems.append((len(poems), p.get('author', ''), p.get('title', ''), segs, os.path.basename(f)))
print('raw poems', nraw, 'regulated-shape 4/8-line uniform 5/7 poems', len(poems), file=sys.stderr)

# ---- polyphonic priors: votes from regulated-verse structural constraints ----
# constraints: in 5-char pos2!=pos4; 7-char pos2!=pos4, pos4!=pos6; final of even
# lines (2,4,6,8) = P (rhyme foot); final of odd lines 3,5,7 = Z.
def fixed(ch):
    t = lex_tones(ch); return next(iter(t)) if len(t) == 1 else None
votes = collections.defaultdict(lambda: [0, 0])  # ch -> [P, Z]
def vote(ch, t): votes[ch][0 if t == 'P' else 1] += 1
opp = {'P': 'Z', 'Z': 'P'}
for _, _, _, segs, _ in poems:
    for li, s in enumerate(segs):
        L = len(s); pairs = [(1, 3)] if L == 5 else [(1, 3), (3, 5)]
        for a, b in pairs:
            for x, y in ((a, b), (b, a)):
                if len(lex_tones(s[x])) == 2 and fixed(s[y]): vote(s[x], opp[fixed(s[y])])
        if len(lex_tones(s[-1])) == 2:
            if li % 2 == 1: vote(s[-1], 'P')
            elif li > 0: vote(s[-1], 'Z')
MIN_N, MIN_SHARE = 8, 0.80
lexicon = {}  # ch -> (tone or '?', cats, pvotes, zvotes)
for ch, cs in char_cats.items():
    t = lex_tones(ch)
    if len(t) == 1: lexicon[ch] = (next(iter(t)), cs, 0, 0, 'unique')
    else:
        p, z = votes[ch]; n = p + z
        if n >= MIN_N and max(p, z) / n >= MIN_SHARE:
            lexicon[ch] = ('P' if p > z else 'Z', cs, p, z, 'prior')
        else:
            lexicon[ch] = ('?', cs, p, z, 'unresolved')
with open(os.path.join(D, 'lexicon.tsv'), 'w', encoding='utf-8') as o:
    o.write('#char\ttone\tcats\tvotesP\tvotesZ\trule\n')
    for ch in sorted(lexicon, key=ord):
        t, cs, p, z, r = lexicon[ch]
        o.write(f'{ch}\t{t}\t{",".join(map(str, cs))}\t{p}\t{z}\t{r}\n')
with open(os.path.join(D, 'categories.tsv'), 'w', encoding='utf-8') as o:
    for i, (n, t) in enumerate(zip(cat_names, cat_tone)): o.write(f'{i}\t{n}\t{t}\n')
st = collections.Counter(v[4] for v in lexicon.values())
print('lexicon', len(lexicon), dict(st), file=sys.stderr)

# ---- line annotation ----
nl = 0; nok = 0
with open(os.path.join(D, 'lines.tsv'), 'w', encoding='utf-8') as o, \
     open(os.path.join(D, 'poems.tsv'), 'w', encoding='utf-8') as op:
    for pid, au, ti, segs, fn in poems:
        op.write(f'{pid}\t{fn}\t{au}\t{ti}\t{len(segs)}\n')
        for li, s in enumerate(segs):
            nl += 1
            tones = ''.join(lexicon[c][0] if c in lexicon else '?' for c in s)
            if '?' not in tones: nok += 1
            o.write(f'{pid}\t{li}\t{s}\t{tones}\n')
print('lines', nl, 'fully resolved', nok, file=sys.stderr)
