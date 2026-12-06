#!/usr/bin/env python3
"""The birds' info for the screen: app/birdinfo.c from tools/birds.txt (rank, name, why), tools/notes.json (Spanish
name, size, where, habitat, finding it, facts), tools/rarity.json and work/status.json (IUCN, from Wikidata), and
work/birds.json (the English name). The FM-1's fonts are plain ASCII: accents come off on the device."""
import json, os, unicodedata
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
def a(s): return unicodedata.normalize('NFKD', s).encode('ascii', 'ignore').decode().replace('"', "'")
rows = [l.split('|') for l in open(os.path.join(HERE, 'birds.txt'), encoding='utf-8') if l[:1].isdigit()]
notes = json.load(open(os.path.join(HERE, 'notes.json'))); rare = json.load(open(os.path.join(HERE, 'rarity.json')))
status = json.load(open(os.path.join(ROOT, 'work', 'status.json')))
EN = {'Callaeas wilsoni': 'North Island Kokako', 'Mimus polyglottos': 'Northern Mockingbird', 'Zonotrichia albicollis': 'White-throated Sparrow',
      'Gavia immer': 'Common Loon', 'Prosthemadera novaeseelandiae': 'Tui', 'Serinus canaria': 'Atlantic Canary',
      'Cracticus torquatus': 'Grey Butcherbird', 'Catharus fuscescens': 'Veery', 'Erithacus rubecula': 'European Robin'}
wd = {b['name']['value']: b.get('en', {}).get('value', '') for b in json.load(open(os.path.join(ROOT, 'work', 'wikidata.json')))['results']['bindings']}
ST = {'LC': 0, 'NT': 1, 'VU': 2, 'EN': 3, 'CR': 4}
out = ['/* SPDX-License-Identifier: MIT', ' * BIG SCREEN BIRDS OF THE WORLD: what a birdwatcher wants to know (tools/make_info.py). */',
       '#include "birdinfo.h"', '', 'const bird_info_t INFO[27] = {']
web = []
for r, sci, why in rows:
    r, sci, why = int(r), sci.strip(), why.strip(); n = notes[str(r)]
    en = EN.get(sci) or wd.get(sci) or sci
    en = ' '.join(w if w.isupper() else w[:1].upper() + w[1:] for w in en.split())
    facts = (n['facts'] + ['', '', ''])[:3]
    q = lambda s: '"' + a(s) + '"'
    out.append('    {' + ', '.join([q(en), q(n['es']), q(sci), q(n['size']), q(n['where']), q(n['habitat']), q(n['find']), q(why),
                                    q(rare[str(r)]), '{' + ', '.join(q(f) for f in facts) + '}', f'{ST.get(status.get(sci, "LC"), 0)}u']) + '},')
    web.append({'rank': r, 'en': en, 'es': n['es'], 'sci': sci, 'iucn': status.get(sci, 'LC'), 'rare': rare[str(r)], 'why': why, **{k: n[k] for k in ('size', 'where', 'habitat', 'find', 'facts')}})
out += ['};', '']
open(os.path.join(ROOT, 'app', 'birdinfo.c'), 'w').write('\n'.join(out))
os.makedirs(os.path.join(ROOT, 'site'), exist_ok=True)
json.dump(web, open(os.path.join(ROOT, 'site', 'birds.json'), 'w'), ensure_ascii=False, indent=1)
print('birdinfo.c, site/birds.json:', len(web), 'birds')
