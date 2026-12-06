#!/usr/bin/env python3
"""Second choices: a named recording for a rank (tools/pick.json), or a search by English name for a bird with none.
Uses fetch.py's polite getter and licence rules. -> work/audio/NN.* replaced, work/birds.json updated."""
import glob, json, os, re, sys, urllib.parse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fetch
W = fetch.WORK
pick = json.load(open(os.path.join(fetch.HERE, 'pick.json')))
birds = json.load(open(os.path.join(W, 'birds.json')))
by = {b['rank']: b for b in birds}
DONE = os.path.join(W, 'alt_done.json')
done = set(json.load(open(DONE))) if os.path.exists(DONE) else set()
for r, want in pick.items():
    if f'{r}:{want}' in done: continue
    r = int(r)
    if want.startswith('File:'):
        cands = list(fetch.info([want]).values())
    else:                                  # a search by name
        d = fetch.get(fetch.API, {'action': 'query', 'format': 'json', 'list': 'search', 'srnamespace': 6, 'srlimit': 20,
                                  'srsearch': f'"{want}" filemime:audio'})
        ts = [s['title'] for s in d['query']['search'] if not re.search(r'slow|remix|mix|soundscape|sonus', s['title'], re.I)]
        cands = [] if not ts else sorted([c for c in fetch.info(ts).values() if fetch.lic_rank(c['license']) < 9],
                       key=lambda c: (fetch.lic_rank(c['license']), abs(min(c.get('duration') or 30, 120) - 30)))
    cands = [c for c in cands if fetch.lic_rank(c['license']) < 9]
    done.add(f'{r}:{want}'); json.dump(sorted(done), open(DONE, 'w'))
    if not cands:
        print(r, 'nothing usable for', want); continue
    a = cands[0]
    for old in glob.glob(os.path.join(W, 'audio', f'{r:02d}.*')): os.remove(old)
    ext = os.path.splitext(urllib.parse.urlparse(a['url']).path)[1].lower()
    open(os.path.join(W, 'audio', f'{r:02d}{ext}'), 'wb').write(fetch.get(a['url'], raw=True))
    by.setdefault(r, {'rank': r})['audio'] = a
    print(r, a['license'], a['title'], flush=True)
    json.dump([by[k] for k in sorted(by)], open(os.path.join(W, 'birds.json'), 'w'), ensure_ascii=False, indent=1)

# photos: tools/img_pick.json {rank: "English name"} -> a photo with an allowed licence, 640 px wide
ip = os.path.join(fetch.HERE, 'img_pick.json')
for r, want in (json.load(open(ip)).items() if os.path.exists(ip) else []):
    r = int(r)
    d = fetch.get(fetch.API, {'action': 'query', 'format': 'json', 'list': 'search', 'srnamespace': 6, 'srlimit': 20,
                              'srsearch': f'"{want}" filetype:bitmap'})
    ts = [s['title'] for s in d['query']['search'] if re.search(r'\.(jpe?g|png)$', s['title'], re.I)]
    cands = [] if not ts else sorted([c for c in fetch.info(ts).values() if fetch.lic_rank(c['license']) < 9], key=lambda c: (fetch.lic_rank(c['license']), -c.get('size', 0)))
    if not cands:
        print(r, 'no photo for', want); continue
    v = cands[0]
    th = fetch.get(fetch.API, {'action': 'query', 'format': 'json', 'titles': v['title'], 'prop': 'imageinfo', 'iiprop': 'url', 'iiurlwidth': 640})
    turl = next(iter(th['query']['pages'].values()))['imageinfo'][0].get('thumburl', v['url'])
    for old in glob.glob(os.path.join(W, 'img', f'{r:02d}.*')): os.remove(old)
    open(os.path.join(W, 'img', f'{r:02d}' + (os.path.splitext(urllib.parse.urlparse(turl).path)[1].lower() or '.jpg')), 'wb').write(fetch.get(turl, raw=True))
    by.setdefault(r, {'rank': r})['image'] = v
    print(r, 'photo', v['license'], v['title'], flush=True)
    json.dump([by[k] for k in sorted(by)], open(os.path.join(W, 'birds.json'), 'w'), ensure_ascii=False, indent=1)
