#!/usr/bin/env python3
"""What the moves do, for the choice after "Fast level-ups", from PokeAPI's data (BSD 3-clause). Writes moves.h.  usage: moves.py <folder with the csv files>"""
import csv, os, re, sys
D = sys.argv[1]; R = lambda f: list(csv.DictReader(open('%s/%s.csv' % (D, f), encoding='utf-8')))
order = {r['id']: int(r['order']) for r in R('version_groups')}
US = '18'                                                       # Ultra Sun and Ultra Moon
prose = {r['move_effect_id']: r['short_effect'] for r in R('move_effect_prose') if r['local_language_id'] == '9'}
types = [None] * 19
for r in R('type_names'):
    if r['local_language_id'] == '9' and int(r['type_id']) < 19: types[int(r['type_id'])] = r['name']
mv = {int(r['id']): r for r in R('moves')}
first = {}
for r in R('move_changelog'):                                   # what it was before that change
    o = order[r['changed_in_version_group_id']]
    if o <= order[US]: continue
    for k in ('type_id', 'power', 'pp', 'accuracy', 'priority', 'effect_id', 'effect_chance'):
        if r[k] and (int(r['move_id']), k) not in first or r[k] and o < first[int(r['move_id']), k][0]: first[int(r['move_id']), k] = (o, r[k])
for (m, k), (o, v) in first.items(): mv[m][k] = v
# The descriptions that are true for another generation, or hard to read.
OWN = {
    'jump-kick': 'If it misses, the user loses half its max HP.', 'high-jump-kick': 'If it misses, the user loses half its max HP.',
    'defog': "Lowers the target's evasion by one stage. Clears Spikes and the like on both sides, and the target's screens.",
    'tailwind': 'For four turns, your side has doubled Speed.', 'pluck': 'If the target holds a berry, the user eats it.', 'bug-bite': 'If the target holds a berry, the user eats it.',
    'encore': 'Forces the target to repeat its last used move for three turns.', 'disable': "Disables the target's last used move for four turns.",
    'hidden-power': "Its type depends on the user's IVs.", 'knock-off': 'Target drops its held item. 1.5 times the damage if it holds one.',
    'conversion': "User's type changes to the type of its first move.", 'weather-ball': "During sun, rain, hail or a sandstorm: double power and the weather's type.",
    'foresight': "Ignores the target's raised evasion. Normal and Fighting moves can hit it even if it's a Ghost.", 'odor-sleuth': "Ignores the target's raised evasion. Normal and Fighting moves can hit it even if it's a Ghost.",
    'miracle-eye': "Ignores the target's raised evasion. Psychic moves can hit it even if it's Dark.", 'fell-stinger': "Raises the user's Attack by three stages if it KOs the target.",
    'chatter': 'Confuses the target.', 'bounce': 'User bounces high into the air and hits next turn. Has a chance to paralyze the target.',
    'shell-smash': "Raises the user's Attack, Special Attack and Speed by two stages. Lowers its Defense and Special Defense by one stage.",
    'whirlpool': 'Traps the target and hurts it every turn for 4-5 turns.', 'secret-power': 'Has a chance to cause an effect that depends on the place.',
}
BIND = {'bind', 'wrap', 'fire-spin', 'clamp', 'sand-tomb', 'magma-storm', 'infestation'}
def text(r):
    n = r['identifier']
    s = OWN.get(n) or ('Traps the target and hurts it every turn for 4-5 turns.' if n in BIND else prose.get(r['effect_id'], ''))
    s = re.sub(r'\[([^\]]*)\]\{[^}]*\}', r'\1', s)
    for a, b in (('’', "'"), ('é', 'e'), ('×', 'x'), ('½', '1/2'), ('⅔', '2/3'), ('–', '-')): s = s.replace(a, b)
    s = re.sub(r'\s+', ' ', s).strip()
    if r['effect_chance']: s = re.sub(r'\ba chance to', 'a %s%% chance to' % r['effect_chance'], s)
    s = re.sub(r'^Inflicts regular damage( with no additional effect)?\.\s*', '', s).replace('Inflicts regular damage and can hit', 'Can also hit')
    p = int(r['priority'])
    if p > 0 and 'first move after' not in s: s = (s + ' Usually goes first.').strip()
    if p < 0: s = (s + ' Usually goes last.').strip()
    assert all(' ' <= c < '\x7f' for c in s), (n, s)
    return s or 'No extra effect.'
top = 728; rows, texts, where = ['{0,0,0,0,0,0}'], [], {}
for m in range(1, top + 1):
    r = mv[m]; s = text(r)
    if s not in where: where[s] = len(texts); texts.append(s)
    kind = int(r['damage_class_id']) - 1                        # 0 status, 1 physical, 2 special
    rows.append('{%s,%d,%s,%s,%s,%d}' % (r['type_id'], kind, r['power'] or 0, r['accuracy'] or 0, r['pp'] or 1, where[s]))
o = ['// Made by moves.py from the data of PokeAPI (https://github.com/PokeAPI/pokeapi, BSD 3-clause). Do not edit.', '#pragma once', '#include <stdint.h>',
     '// kind: 0 status, 1 physical, 2 special. power 0: none, or it depends. accuracy 0: cannot miss, or does not matter',
     'struct MoveRow { uint8_t type, kind, power, accuracy, pp; uint16_t text; };', 'static const MoveRow MOVE[%d] = {%s};' % (top + 1, ','.join(rows)),
     'static const char *const MOVETYPE[19] = {%s};' % ','.join('"%s"' % (t or '') for t in types), 'static const char *const MOVETEXT[%d] = {' % len(texts)]
o += ['"%s",' % t for t in texts] + ['};']
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'moves.h'), 'w').write('\n'.join(o) + '\n')
print(top, 'moves,', len(texts), 'descriptions,', sum(map(len, texts)), 'letters, longest', max(map(len, texts)))
