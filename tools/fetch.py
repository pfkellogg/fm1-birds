#!/usr/bin/env python3
"""Fetch each bird's facts, photo and a song recording from Wikidata and Wikimedia Commons, with their licences.

  fetch.py            -> work/birds.json, work/audio/NN.*, work/img/NN.*

Recordings and photos are taken only under licences that allow use in this firmware: public domain, CC0, CC BY
(preferred), or CC BY-SA (credited; data derived from them is CC BY-SA too). Never NC or ND.
"""
import glob, json, os, re, sys, time, urllib.error, urllib.parse, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(HERE, '..', 'work')
UA = {'User-Agent': 'fm1-birds-builder/1.0 (open-source synth firmware research)'}
API = 'https://commons.wikimedia.org/w/api.php'

def get(url, params=None, raw=False):
    if params: url += '?' + urllib.parse.urlencode(params)
    for k in range(8):
        try:
            time.sleep(1.0)                        # gently: Wikimedia asks bots to go slowly
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60) as r:
                b = r.read()
                return b if raw else json.loads(b)
        except urllib.error.HTTPError as e:
            err = e
            wait = int(e.headers.get('Retry-After') or 0) if e.code == 429 else 0
            time.sleep(max(wait, 15 * (k + 1)) if e.code == 429 else 3 + 3 * k)
        except Exception as e:
            time.sleep(3 + 3 * k); err = e
    raise err

def lic_rank(short):
    s = (short or '').lower()
    if 'nc' in s.split('-') or ' nc' in s or '-nc' in s or 'nd' in s.split('-') or '-nd' in s: return 9
    if 'public domain' in s or s.startswith('pd') or 'cc0' in s: return 0
    if 'by-sa' in s or 'by sa' in s: return 2
    if 'cc by' in s or 'cc-by' in s: return 1
    return 9

def info(titles):
    d = get(API, {'action': 'query', 'format': 'json', 'titles': '|'.join(titles), 'prop': 'imageinfo',
                  'iiprop': 'url|mime|size|extmetadata', 'iiextmetadatafilter': 'LicenseShortName|Artist|LicenseUrl|Credit'})
    out = {}
    for p in d['query'].get('pages', {}).values():
        if 'imageinfo' not in p: continue
        ii = p['imageinfo'][0]; em = ii.get('extmetadata', {})
        out[p['title']] = {'title': p['title'], 'url': ii['url'], 'mime': ii.get('mime', ''), 'size': ii.get('size', 0),
                           'duration': ii.get('duration'), 'license': em.get('LicenseShortName', {}).get('value', ''),
                           'artist': re.sub('<[^>]+>', '', em.get('Artist', {}).get('value', '')).strip(),
                           'page': 'https://commons.wikimedia.org/wiki/' + urllib.parse.quote(p['title'].replace(' ', '_'))}
    return out

def audio_candidates(name, p51):
    titles = ['File:' + urllib.parse.unquote(p51)] if p51 else []
    d = get(API, {'action': 'query', 'format': 'json', 'list': 'search', 'srnamespace': 6, 'srlimit': 30,
                  'srsearch': f'"{name}" filemime:audio'})
    titles += [s['title'] for s in d['query']['search']]
    seen, cands = set(), []
    for i in range(0, len(titles), 40):
        for t, v in info(titles[i:i + 40]).items():
            if t in seen or not v['mime'].startswith(('audio', 'application/ogg', 'video/webm')): continue
            seen.add(t); cands.append(v)
    def key(v):
        dur = v['duration'] or 30
        song = 0 if re.search(r'song|canto|chant|gesang', v['title'], re.I) else 1
        call = 1 if re.search(r'call|alarm|flight|juvenile|begging', v['title'], re.I) else 0
        return (lic_rank(v['license']), song + call, abs(min(dur, 120) - 25))
    return sorted([c for c in cands if lic_rank(c['license']) < 9], key=key)

def main():
    rows = [l.split('|') for l in open(os.path.join(HERE, 'birds.txt'), encoding='utf-8') if l[:1].isdigit()]
    wd = json.load(open(os.path.join(WORK, 'wikidata.json')))['results']['bindings']
    by = {}
    for b in wd: by.setdefault(b['name']['value'], []).append(b)
    os.makedirs(os.path.join(WORK, 'audio'), exist_ok=True); os.makedirs(os.path.join(WORK, 'img'), exist_ok=True)
    path = os.path.join(WORK, 'birds.json')
    done = {b['rank']: b for b in json.load(open(path))} if os.path.exists(path) else {}
    birds = []
    for rank, name, why in rows:
        rank, name, why = int(rank), name.strip(), why.strip()
        if rank in done and done[rank].get('audio') and done[rank].get('image') and glob.glob(os.path.join(WORK, 'audio', f'{rank:02d}.*')):
            birds.append(done[rank]); continue
        bs = by.get(name, [{}])
        g = lambda k: next((b[k]['value'] for b in bs if k in b), '')
        iucns = sorted({b['iucnLabel']['value'] for b in bs if 'iucnLabel' in b})
        bird = {'rank': rank, 'sci': name, 'why': why, 'en': g('en'), 'qid': g('item').split('/')[-1], 'iucn_wd': iucns}
        img = g('image')
        if img:
            t = 'File:' + urllib.parse.unquote(img.split('/')[-1])
            v = info([t]).get(t.replace('_', ' ')) or next(iter(info([t]).values()), None)
            if v and lic_rank(v['license']) < 9:
                bird['image'] = v
                ext = os.path.splitext(urllib.parse.urlparse(v['url']).path)[1].lower()
                thumb = get(API, {'action': 'query', 'format': 'json', 'titles': t, 'prop': 'imageinfo', 'iiprop': 'url', 'iiurlwidth': 640})
                turl = next(iter(thumb['query']['pages'].values()))['imageinfo'][0].get('thumburl', v['url'])
                open(os.path.join(WORK, 'img', f'{rank:02d}{os.path.splitext(urllib.parse.urlparse(turl).path)[1].lower() or ext}'), 'wb').write(get(turl, raw=True))
        cands = audio_candidates(name, g('audio').split('/')[-1] if g('audio') else '')
        bird['audio_candidates'] = cands[:6]
        if cands:
            a = cands[0]
            ext = os.path.splitext(urllib.parse.urlparse(a['url']).path)[1].lower()
            open(os.path.join(WORK, 'audio', f'{rank:02d}{ext}'), 'wb').write(get(a['url'], raw=True))
            bird['audio'] = a
        print(f"{rank:2d} {name:30} img {bird.get('image', {}).get('license', '-'):14} audio {bird.get('audio', {}).get('license', '-'):14} "
              f"{bird.get('audio', {}).get('title', '')[:60]}", flush=True)
        birds.append(bird)
        json.dump(birds + [b for r, b in done.items() if r > rank], open(path, 'w'), ensure_ascii=False, indent=1)

if __name__ == '__main__':
    main()
