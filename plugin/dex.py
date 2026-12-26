#!/usr/bin/env python3
"""Species, moves and names for "Fast level-ups", from PokeAPI's data (BSD 3-clause). Writes dex.h.  usage: dex.py <folder with the csv files>"""
import collections, csv, os, sys
D = sys.argv[1]; R = lambda f: list(csv.DictReader(open('%s/%s.csv' % (D, f), encoding='utf-8')))
order = {r['id']: int(r['order']) for r in R('version_groups')}
US = '18'                                                       # Ultra Sun and Ultra Moon
pk = {r['id']: r for r in R('pokemon')}; sp = {int(r['id']): r for r in R('pokemon_species')}
stats = collections.defaultdict(dict)
for r in R('pokemon_stats'): stats[r['pokemon_id']][int(r['stat_id'])] = int(r['base_stat'])
past = {}
for r in R('pokemon_stats_past'):                               # value up to and including that generation
    k = (r['pokemon_id'], int(r['stat_id'])); g = int(r['generation_id'])
    if g >= 7 and (k not in past or g < past[k][0]): past[k] = (g, int(r['base_stat']))
for (p, s), (g, v) in past.items():
    if s <= 6: stats[p][s] = v
learn = collections.defaultdict(list)
for r in R('pokemon_moves'):
    if r['version_group_id'] == US and r['pokemon_move_method_id'] == '1' and int(r['level']) > 1:
        learn[r['pokemon_id']].append((int(r['level']), int(r['order'] or 0), int(r['move_id'])))
evo = {}
for r in R('pokemon_evolution'):
    e = int(r['evolved_species_id'])
    if e > 807 or r['evolution_trigger_id'] != '1' or r['region_id'] not in ('', '7'): continue
    frm = sp[e]['evolves_from_species_id']
    if frm: evo[int(frm)] = min(evo.get(int(frm), 101), int(r['minimum_level'] or 2))
forms = collections.defaultdict(list)
for f in R('pokemon_forms'):
    s = int(pk[f['pokemon_id']]['species_id'])
    if s > 807 or any(x in f['identifier'] for x in ('galar', 'hisui', 'paldea', 'gmax', 'starter')): continue
    forms[s].append((int(f['form_order']), f['pokemon_id']))
rows, moves, where = [], [], {}
def row(s, form, p):
    l = tuple((a, m) for a, o, m in sorted(learn[p] or learn[str(s)]))
    if l not in where: where[l] = len(moves); moves.extend(l)
    st = stats[p]
    rows.append((s, form, int(sp[s]['growth_rate_id']) - 1, evo.get(s, 0), [st[i] for i in (1, 2, 3, 6, 4, 5)], where[l], len(l)))
for s in range(1, 808):
    fs = [p for o, p in sorted(forms[s])]
    row(s, 0, str(s))
    if s == 25: continue                                        # its caps change nothing
    for i, p in enumerate(fs):
        if i and p != str(s): row(s, i, p)
exp = [[0] * 101 for _ in range(6)]
for r in R('experience'):
    if int(r['growth_rate_id']) <= 6: exp[int(r['growth_rate_id']) - 1][int(r['level'])] = int(r['experience'])
pp = {int(r['id']): int(r['pp'] or 1) for r in R('moves')}
ch = {}
for r in R('move_changelog'):                                   # what it was before that change
    if r['pp'] and order[r['changed_in_version_group_id']] > order[US]:
        k = int(r['move_id']); o = order[r['changed_in_version_group_id']]
        if k not in ch or o < ch[k][0]: ch[k] = (o, int(r['pp']))
for k, (o, v) in ch.items(): pp[k] = v
used = sorted({m for a, m in moves}); top = max(728, max(used))
names = {l: {} for l in '95678'}
for r in R('move_names'):
    if r['local_language_id'] in names: names[r['local_language_id']][int(r['move_id'])] = r['name']
o = ['// Made by dex.py from the data of PokeAPI (https://github.com/PokeAPI/pokeapi, BSD 3-clause). Do not edit.', '#pragma once', '#include <stdint.h>',
     '// base: HP, Attack, Defence, Speed, Special Attack, Special Defence. hold: evolves on a level-up from this level on, 0 = does not',
     'struct DexRow { uint16_t species; uint8_t form, growth, hold, base[6], moves; uint16_t first; };', 'struct DexMove { uint8_t level; uint16_t move; };']
o.append('static const DexRow DEX[] = {\n' + ',\n'.join('{%d,%d,%d,%d,{%s},%d,%d}' % (s, f, g, h, ','.join(map(str, b)), n, w) for s, f, g, h, b, w, n in rows) + ' };')
o.append('static const DexMove DEXMOVE[] = {' + ','.join('{%d,%d}' % m for m in moves) + '};')
o.append('static const uint32_t DEXEXP[6][101] = {' + ','.join('{' + ','.join(map(str, e)) + '}' for e in exp) + '};')
o.append('static const uint8_t MOVEPP[%d] = {%s};' % (top + 1, ','.join(str(pp.get(i, 1) if i else 0) for i in range(top + 1))))
q = lambda s: '"%s"' % (s or '').replace('\\', '').replace('"', '')
o.append('static const char *const MOVENAME[5][%d] = {     // English, French, German, Italian, Spanish' % (top + 1))
for l in '95687': o.append('{' + ','.join(q(names[l].get(i) or names['9'].get(i)) if i in names['9'] else '0' for i in range(top + 1)) + '},')
o.append('};')
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dex.h'), 'w', encoding='utf-8').write('\n'.join(o) + '\n')
print(len(rows), 'rows,', len(moves), 'moves to learn,', len(used), 'different; changed since:', {k: v[1] for k, v in ch.items()})
