#!/usr/bin/env python3
"""Stage 2: classify annotated lines into regulated line types, build pools,
authentic couplets, corpus-derived theme associations, prove per-cell
coverage, and emit src/gen_tables.c + src/gen_tables.h + data/stage2_stats.json."""
import os, sys, math, json, collections
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, 'data'); S = os.path.join(ROOT, 'src')
TYPES = {5: ['ZZPPZ', 'PPZZP', 'PPPZZ', 'ZZZPP'], 7: ['PPZZPPZ', 'ZZPPZZP', 'ZZPPPZZ', 'PPZZZPP']}
STRICT = {5: (1, 3, 4), 7: (1, 3, 5, 6)}
# Skeletons: sequences of line types (0=A 1=B 2=C 3=D); rhymed = ends in P.
SKEL = [(0, 1, 2, 3), (3, 1, 2, 3), (2, 3, 0, 1), (1, 3, 0, 1)]
THEME_KEYS = '山風雲春花水月秋江夜寒雨煙草玉雪酒樓馬塵林松竹鳥柳宮霜夢書仙海龍'  # 32, from top-200 freq list
assert len(THEME_KEYS) == 32
MIN_FEET, MIN_RHYMED_LINES = 4, 12   # per rhymed slot pool, for a category to be eligible

lex = {}; order = []
for l in open(os.path.join(D, 'lexicon.tsv'), encoding='utf-8'):
    if l.startswith('#'): continue
    ch, t, cs, p, z, r = l.rstrip('\n').split('\t')
    lex[ch] = (t, [int(x) for x in cs.split(',')], int(p), int(z), r); order.append(ch)
cats = [l.rstrip('\n').split('\t') for l in open(os.path.join(D, 'categories.tsv'), encoding='utf-8')]
poems = {}
for l in open(os.path.join(D, 'poems.tsv'), encoding='utf-8'):
    pid, fn, au, ti, n = l.rstrip('\n').split('\t'); poems[int(pid)] = (fn, au, ti, int(n))

def ltype(s, t):
    L = len(t)
    for k, pat in enumerate(TYPES[L]):
        if all(t[i] == pat[i] for i in STRICT[L]): break
    else: return None
    for i in range(1, L - 1):
        if t[i] == 'P' and t[i - 1] == 'Z' and t[i + 1] == 'Z': return None   # isolated level (incl. 孤平)
    if t[-3:] in ('PPP', 'ZZZ'): return None                                    # 三平尾 / 三仄尾
    if t[-1] == 'P':
        if not foot_cat.get(s[-1]): return None
    return k

# rhyme-foot category priors for chars listed in >1 level category: vote by the
# majority category of single-category feet in the same poem (even-line finals).
plain_lines = collections.defaultdict(dict)
for l in open(os.path.join(D, 'lines.tsv'), encoding='utf-8'):
    pid, pos, s_, t_ = l.rstrip('\n').split('\t'); plain_lines[int(pid)][int(pos)] = s_
def lvl(ch): return [c for c in lex[ch][1] if c < 30] if ch in lex else []
fvote = collections.defaultdict(collections.Counter)
for pid, d in plain_lines.items():
    feet = [d[i][-1] for i in sorted(d) if i % 2 == 1]
    uni = collections.Counter(lvl(f)[0] for f in feet if len(lvl(f)) == 1)
    if not uni: continue
    pc, pn = uni.most_common(1)[0]
    if pn < 2: continue
    for f in feet:
        if len(lvl(f)) > 1 and pc in lvl(f): fvote[f][pc] += 1
foot_cat = {}; foot_rule = collections.Counter()
for ch in lex:
    lv = lvl(ch)
    if len(lv) == 1: foot_cat[ch] = lv; foot_rule['single'] += 1
    elif len(lv) > 1:
        v = fvote[ch]; n = sum(v.values())
        if n >= 3 and v.most_common(1)[0][1] / n >= 0.8: foot_cat[ch] = [v.most_common(1)[0][0]]; foot_rule['prior'] += 1
        else: foot_cat[ch] = []; foot_rule['unresolved'] += 1
print('foot categories', dict(foot_rule), file=sys.stderr)

lines = {}     # text -> (id, pid, pos, type)
plines = collections.defaultdict(dict)  # pid -> pos -> text
poem_chars = collections.defaultdict(set)
nres = 0
for l in open(os.path.join(D, 'lines.tsv'), encoding='utf-8'):
    pid, pos, s, t = l.rstrip('\n').split('\t'); pid = int(pid); pos = int(pos)
    if all(c in lex for c in s): poem_chars[pid].update(s)
    if '?' in t: continue
    nres += 1
    k = ltype(s, t)
    if k is None: continue
    plines[pid][pos] = s
    if s not in lines: lines[s] = (len(lines), pid, pos, k)
print('resolved', nres, 'valid unique lines', len(lines), file=sys.stderr)

# theme associations (poem-level PMI over regulated-shape poems)
dfc = collections.Counter(); joint = {k: collections.Counter() for k in THEME_KEYS}
for pid, cs in poem_chars.items():
    dfc.update(cs)
    for k in THEME_KEYS:
        if k in cs: joint[k].update(cs)
N = len(poem_chars); theme = collections.defaultdict(int); assoc = {}
for bi, k in enumerate(THEME_KEYS):
    sc = []
    for c, j in joint[k].items():
        if c == k or j < 15 or dfc[c] < 30: continue
        sc.append((math.log(j * N / (dfc[k] * dfc[c])), c))
    sc.sort(key=lambda x: (-x[0], ord(x[1])))
    top = [k] + [c for _, c in sc[:40]]; assoc[k] = ''.join(top)
    for c in top: theme[c] |= 1 << bi

# pools
idx = sorted(lines.items(), key=lambda kv: kv[1][0])
L_of = {s: len(s) for s in lines}
pool = collections.defaultdict(list)   # (len, type, cat or 30=none) -> [lid]
for s, (lid, pid, pos, k) in idx:
    L = len(s)
    if TYPES[L][k][-1] == 'P':
        for c in foot_cat[s[-1]]: pool[(L, k, c)].append(lid)
    else: pool[(L, k, 30)].append(lid)
couple = collections.defaultdict(list)  # (len, tx, ty, cat) -> [(la, lb, pid)]
for pid in sorted(plines):
    d = plines[pid]
    for j in range(0, poems[pid][3], 2):
        if j in d and j + 1 in d:
            a, b = d[j], d[j + 1]
            ka, kb = lines[a][3], lines[b][3]; L = len(a)
            if TYPES[L][kb][-1] != 'P' or a[-1] == b[-1]: continue
            for c in foot_cat[b[-1]]:
                if TYPES[L][ka][-1] == 'P' and c not in foot_cat[a[-1]]: continue
                couple[(L, ka, kb, c)].append((lines[a][0], lines[b][0], pid, j))

# coverage proof + eligibility
elig = {}; proof = []
for L in (5, 7):
    for si, sk in enumerate(SKEL):
        ok = []
        for c in range(30):
            good = True; cell = {'len': L, 'skel': si, 'cat': c}
            for slot, k in enumerate(sk):
                if TYPES[L][k][-1] == 'P':
                    pl = pool.get((L, k, c), []); feet = {idx[i][0][-1] for i in pl}
                    cell[f'slot{slot}'] = [len(pl), len(feet)]
                    if len(feet) < MIN_FEET or len(pl) < MIN_RHYMED_LINES: good = False
                else:
                    pl = pool.get((L, k, 30), []); cell[f'slot{slot}'] = [len(pl)]
                    if len(pl) < 4: good = False
            cell['eligible'] = good; proof.append(cell)
            if good: ok.append(c)
        elig[(L, si)] = ok
        print(L, si, len(ok), ''.join(cats[c][1][-1] for c in ok), file=sys.stderr)

# ---- used poems (provenance) ----
used_p = sorted({v[1] for v in lines.values()} | {t[2] for v in couple.values() for t in v})
pmap = {p: i for i, p in enumerate(used_p)}
chars = order  # all lexicon chars, sorted by code point
cid = {c: i for i, c in enumerate(chars)}
assert len(chars) < 65536

def emit_arr(o, ctype, name, vals, per=24):
    o.write(f'const {ctype} {name}[{len(vals)}] = {{\n')
    for i in range(0, len(vals), per): o.write(','.join(map(str, vals[i:i + per])) + ',\n')
    o.write('};\n')

blob = bytearray(); def_off = []
def addstr(x):
    off = len(blob); blob.extend(x.encode('utf-8')); blob.append(0); return off
poem_off = []
for p in used_p:
    fn, au, ti, n = poems[p]
    poem_off += [addstr(au), addstr(ti), addstr(fn)]

NL = len(idx)
lch = []; lpoem = []; lpos = []; ltyp = []; llen = []
for s, (lid, pid, pos, k) in idx:
    lch += [cid[c] for c in s] + [0] * (7 - len(s)); lpoem.append(pmap[pid]); lpos.append(pos); ltyp.append(k); llen.append(len(s))
# pool table: key = ((L==7)*4 + type)*31 + cat
pkeys = 2 * 4 * 31; poff = [0]; pdata = []
for key in range(pkeys):
    L = 7 if key // 124 else 5; k = (key // 31) % 4; c = key % 31
    pdata += pool.get((L, k, c), []); poff.append(len(pdata))
# couplet table: key = ((L==7)*16 + tx*4 + ty)*30 + cat
ckeys = 2 * 16 * 30; coff = [0]; cdata = []
for key in range(ckeys):
    L = 7 if key // 480 else 5; tx = (key // 120) % 4; ty = (key // 30) % 4; c = key % 30
    for a, b, p, j in couple.get((L, tx, ty, c), []): cdata += [a, b, pmap[p], j]
    coff.append(len(cdata) // 4)
eoff = [0]; edata = []
for L in (5, 7):
    for si in range(4): edata += elig[(L, si)]; eoff.append(len(edata))

with open(os.path.join(S, 'gen_tables.c'), 'w', encoding='utf-8') as o:
    o.write('/* GENERATED by prep/stage2_index.py -- do not edit. Data: chinese-poetry@b8594f8 (MIT),\n   pingshui_rhyme@0d6b05a (MIT). */\n#include "gen_tables.h"\n')
    emit_arr(o, 'uint32_t', 'T_CHAR_CP', [ord(c) for c in chars])
    emit_arr(o, 'uint8_t', 'T_CHAR_TONE', [{'P': 0, 'Z': 1, '?': 2}[lex[c][0]] for c in chars])
    emit_arr(o, 'uint8_t', 'T_CHAR_RULE', [{'unique': 0, 'prior': 1, 'unresolved': 2}[lex[c][4]] for c in chars])
    emit_arr(o, 'uint32_t', 'T_CHAR_LVL', [sum(1 << x for x in foot_cat.get(c, [])) for c in chars])
    emit_arr(o, 'uint8_t', 'T_CHAR_FIRSTCAT', [lex[c][1][0] for c in chars])
    emit_arr(o, 'uint32_t', 'T_CHAR_THEME', [theme.get(c, 0) for c in chars])
    emit_arr(o, 'uint16_t', 'T_LINE_CH', lch)
    emit_arr(o, 'uint16_t', 'T_LINE_POEM', lpoem)
    emit_arr(o, 'uint8_t', 'T_LINE_POS', lpos)
    emit_arr(o, 'uint8_t', 'T_LINE_TYPE', ltyp)
    emit_arr(o, 'uint8_t', 'T_LINE_LEN', llen)
    emit_arr(o, 'uint32_t', 'T_POOL_OFF', poff)
    emit_arr(o, 'uint32_t', 'T_POOL', pdata)
    emit_arr(o, 'uint32_t', 'T_COUP_OFF', coff)
    emit_arr(o, 'uint32_t', 'T_COUP', cdata)
    emit_arr(o, 'uint8_t', 'T_ELIG_OFF', eoff)
    emit_arr(o, 'uint8_t', 'T_ELIG', edata)
    emit_arr(o, 'uint32_t', 'T_POEM_STR', poem_off)
    emit_arr(o, 'uint8_t', 'T_STR', list(blob), per=40)
    emit_arr(o, 'uint32_t', 'T_THEME_KEY', [ord(c) for c in THEME_KEYS])
    cat_off = []; cb = bytearray()
    for c in cats: cat_off.append(len(cb)); cb.extend(c[1].encode()); cb.append(0)
    emit_arr(o, 'uint16_t', 'T_CAT_OFF', cat_off)
    emit_arr(o, 'uint8_t', 'T_CAT_STR', list(cb), per=40)
with open(os.path.join(S, 'gen_tables.h'), 'w', encoding='utf-8') as o:
    o.write(f'''/* GENERATED by prep/stage2_index.py -- do not edit. */
#ifndef HDJ_GEN_TABLES_H
#define HDJ_GEN_TABLES_H
#include <stdint.h>
#define T_NCHAR {len(chars)}u
#define T_NLINE {NL}u
#define T_NPOEM {len(used_p)}u
#define T_NCOUP {len(cdata)//4}u
#define T_NCAT 106u
#define T_NLEVEL 30u
extern const uint32_t T_CHAR_CP[], T_CHAR_LVL[], T_CHAR_THEME[], T_POOL_OFF[], T_POOL[], T_COUP_OFF[], T_COUP[], T_POEM_STR[], T_THEME_KEY[];
extern const uint8_t T_CHAR_TONE[], T_CHAR_RULE[], T_CHAR_FIRSTCAT[], T_LINE_POS[], T_LINE_TYPE[], T_LINE_LEN[], T_ELIG_OFF[], T_ELIG[], T_STR[], T_CAT_STR[];
extern const uint16_t T_LINE_CH[], T_LINE_POEM[], T_CAT_OFF[];
#endif
''')
assert len(used_p) < 65536
json.dump({'valid_unique_lines': NL, 'couplets': len(cdata) // 4, 'poems_referenced': len(used_p),
           'eligible': {f'{L}-{si}': [cats[c][1] for c in elig[(L, si)]] for L in (5, 7) for si in range(4)},
           'theme_assoc': assoc, 'foot_rule': dict(foot_rule), 'foot_prior': {c: cats[v[0]][1] for c, v in sorted(foot_cat.items()) if len(lvl(c)) > 1 and v}, 'coverage_proof': proof, 'rule': {'MIN_FEET': MIN_FEET, 'MIN_RHYMED_LINES': MIN_RHYMED_LINES}},
          open(os.path.join(D, 'stage2_stats.json'), 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
print('lines', NL, 'couplets', len(cdata) // 4, 'poems', len(used_p), file=sys.stderr)
