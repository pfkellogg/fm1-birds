#!/usr/bin/env python3
"""Pack the traced songs (work/trace/NN.json) into app/songs.c: per bird a pitch (MIDI x 256) and a loudness
(0..255) every 5 ms for each whistle, and its harmonics. A bird without a trace yet gets a short silent song."""
import json, math, os
HERE = os.path.dirname(os.path.abspath(__file__))
TR = os.path.join(HERE, '..', 'work', 'trace')
out = ['/* SPDX-License-Identifier: CC-BY-SA-4.0 (data traced from the recordings credited in README.md)',
       ' * BIG SCREEN BIRDS OF THE WORLD: the songs, traced by tools/trace.py, packed by tools/make_songs.py. */',
       '#include "birds.h"', '']
rows, total = [], 0
def midi(f): return 0 if f <= 0 else max(1, min(65535, round((69 + 12 * math.log2(f / 440.0)) * 256)))
for r in range(1, 28):
    p = os.path.join(TR, f'{r:02d}.json')
    d = json.load(open(p)) if os.path.exists(p) else {'f1': [0, 0], 'a1': [0, 0], 'f2': [], 'a2': [], 'h2': 0, 'h3': 0}
    n = len(d['f1'])
    p1 = [midi(f) for f in d['f1']]; a1 = [min(255, round(a * 255)) for a in d['a1']]
    two = any(a > 0 for a in d['a2'])
    out.append(f'static const uint16_t P1_{r}[{n}] = {{{",".join(map(str, p1))}}};')
    out.append(f'static const uint8_t A1_{r}[{n}] = {{{",".join(map(str, a1))}}};')
    total += 3 * n
    if two:
        p2 = [midi(f) for f in d['f2']]; a2 = [min(255, round(a * 255)) for a in d['a2']]
        out.append(f'static const uint16_t P2_{r}[{n}] = {{{",".join(map(str, p2))}}};')
        out.append(f'static const uint8_t A2_{r}[{n}] = {{{",".join(map(str, a2))}}};')
        total += 3 * n
    h2, h3 = min(255, round(d['h2'] * 255)), min(255, round(d['h3'] * 255))
    rows.append(f'    {{P1_{r}, A1_{r}, {f"P2_{r}" if two else "0"}, {f"A2_{r}" if two else "0"}, {n}u, {h2}u, {h3}u}},')
out += ['', 'const song_t SONGS[NBIRD] = {'] + rows + ['};', '']
open(os.path.join(HERE, '..', 'app', 'songs.c'), 'w').write('\n'.join(out))
print(f'songs.c: {total / 1024:.1f} KB of song data')
