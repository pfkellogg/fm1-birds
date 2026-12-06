#!/usr/bin/env python3
"""The page for aikellogg.com/birds/: site/index.html from site/birds.json (the notes), work/birds.json (the credits:
who made each photo and recording, and its licence) and site/audio/NN.mp3 (the FM-1's own song, from the simulator).
A preview: no download, no install (the firmware is private for now)."""
import html, json, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..'); SITE = os.path.join(ROOT, 'site')
birds = json.load(open(os.path.join(SITE, 'birds.json')))
cred = {b['rank']: b for b in json.load(open(os.path.join(ROOT, 'work', 'birds.json')))}
VIDEO = open(os.path.join(SITE, 'video.txt')).read().strip() if os.path.exists(os.path.join(SITE, 'video.txt')) else ''
STATUS = {'LC': ('Least Concern', '#46aa5a'), 'NT': ('Near Threatened', '#aac83c'), 'VU': ('Vulnerable', '#f0a028'),
          'EN': ('Endangered', '#e65028'), 'CR': ('Critically Endangered', '#c81e28')}
e = html.escape

def credit(x, what):
    if not x: return ''
    who = e(x.get('artist') or 'unknown')[:120]
    return f'{what}: <a href="{e(x["page"])}">{who}</a>, {e(x.get("license", ""))}'

cards = []
for b in birds:
    r = b['rank']; st, col = STATUS.get(b['iucn'], STATUS['LC'])
    c = cred.get(r, {})
    have = lambda f: os.path.exists(os.path.join(SITE, 'audio', f))
    audio = ''
    if have(f'{r:02d}-real.mp3'):
        audio += f'<div class="ab"><span>Real recording</span><audio controls preload="none" src="audio/{r:02d}-real.mp3"></audio></div>'
    if have(f'{r:02d}.mp3'):
        audio += f'<div class="ab"><span>FM-1, synthesized</span><audio controls preload="none" src="audio/{r:02d}.mp3"></audio></div>'
    facts = ''.join(f'<li>{e(f)}</li>' for f in b['facts'])
    cards.append(f'''
  <article class="bird" id="b{r}">
    <img src="img/{r:02d}.jpg" alt="{e(b['en'])} ({e(b['sci'])})" width="480" height="480" loading="lazy">
    <div class="txt">
      <div class="rank"><span class="n" style="background:{col}">#{r}</span> <span class="st" style="color:{col}">{st}</span></div>
      <h3>{e(b['en'])}</h3>
      <p class="names"><span class="es">{e(b['es'])}</span> · <i>{e(b['sci'])}</i> · {e(b['size'])}</p>
      <p class="why">{e(b['why'][:1].upper() + b['why'][1:])}.</p>
      {audio}
      <dl>
        <dt>Where it lives</dt><dd>{e(b['where'][:1].upper() + b['where'][1:])}</dd>
        <dt>Habitat</dt><dd>{e(b['habitat'][:1].upper() + b['habitat'][1:])}</dd>
        <dt>How to find it</dt><dd>{e(b['find'][:1].upper() + b['find'][1:])}</dd>
        <dt>How rare</dt><dd>{e(b['rare'])}. IUCN Red List: {st}.</dd>
      </dl>
      <ul class="facts">{facts}</ul>
      <p class="cred">{credit(c.get('image'), 'Photo')}<br>{credit(c.get('audio'), 'Song traced from')}</p>
    </div>
  </article>''')

video = (f'<div class="video"><iframe src="https://www.youtube-nocookie.com/embed/{e(VIDEO)}" title="BIG SCREEN Birds of the World" '
         f'allow="encrypted-media; picture-in-picture; fullscreen" loading="lazy"></iframe></div>') if VIDEO else ''
index = ''.join(f'<li><a href="#b{b["rank"]}">{e(b["en"])}</a></li>' for b in birds)
page = f'''<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>BIG SCREEN Birds of the World: 27 bird songs on the FM-1</title>
<meta name="description" content="27 of the world's most beautiful bird songs, ranked from the most exotic, on the M-VAVE FM-1: each song traced from a real recording, with what a birdwatcher wants to know. A preview.">
<link rel="icon" href="/favicon.svg">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow+Semi+Condensed:wght@500;600;700;800&family=Source+Sans+3:wght@400;600&display=swap">
<style>
:root{{--bg:#f4f6f0;--panel:#fff;--fg:#17201a;--muted:#55635a;--line:#dce3d8;--accent:#2f6b3f;--gold:#9a7417;
  --display:"Barlow Semi Condensed","Arial Narrow",system-ui,sans-serif;--body:"Source Sans 3",system-ui,-apple-system,sans-serif}}
@media (prefers-color-scheme: dark){{:root{{--bg:#0e1410;--panel:#162019;--fg:#eef0e6;--muted:#a9b6aa;--line:#2a372d;--accent:#7fd48f;--gold:#f0c85a;color-scheme:dark}}}}
body{{margin:0;background:var(--bg);color:var(--fg);font:17px/1.55 var(--body)}}
.wrap{{max-width:1040px;margin:0 auto;padding:2rem max(16px,env(safe-area-inset-left)) 4rem}}
h1,h2,h3{{font-family:var(--display);line-height:1.1;margin:0}}
h1{{font-size:clamp(2.4rem,6.5vw,4.2rem);font-weight:800;color:var(--accent)}}
h2{{font-size:1.8rem;margin:2.2rem 0 .8rem}}
a{{color:var(--accent)}}
.home{{font-family:var(--display);text-decoration:none}}
.lede{{font-size:1.2rem;color:var(--muted);max-width:62ch;margin:.8rem 0}}
.note{{border-left:4px solid var(--gold);padding:.6rem 1rem;background:var(--panel);max-width:62ch}}
.video{{position:relative;aspect-ratio:16/9;border-radius:12px;overflow:hidden;border:1px solid var(--line);margin:1.4rem 0}}
.video iframe{{position:absolute;inset:0;width:100%;height:100%;border:0}}
.index{{columns:3 14rem;padding-left:1.2rem;font-family:var(--display);font-size:1.05rem}}
.bird{{display:grid;grid-template-columns:minmax(0,300px) minmax(0,1fr);gap:1.4rem;padding:1.6rem 0;border-top:1px solid var(--line)}}
.bird img{{width:100%;height:auto;border-radius:12px;display:block}}
.rank{{font-family:var(--display);font-weight:700}}
.rank .n{{color:#0e1410;border-radius:8px;padding:.05rem .55rem;font-size:1.3rem}}
.bird h3{{font-size:2rem;margin:.3rem 0 .1rem}}
.names{{color:var(--muted);margin:0 0 .5rem}} .names .es{{color:var(--gold);font-weight:600}}
.why{{font-size:1.1rem;margin:.2rem 0 .6rem}}
audio{{width:100%;max-width:420px}}
.ab{{display:grid;grid-template-columns:9.5rem 1fr;align-items:center;gap:.6rem;margin:.3rem 0}} .ab span{{font-family:var(--display);font-weight:700;color:var(--gold)}}
dl{{display:grid;grid-template-columns:max-content 1fr;gap:.25rem 1rem;margin:.8rem 0}}
dt{{font-family:var(--display);font-weight:700;color:var(--accent)}} dd{{margin:0}}
.facts{{margin:.4rem 0;padding-left:1.2rem}}
.cred{{font-size:.85rem;color:var(--muted)}}
table{{border-collapse:collapse}} td{{padding:.3rem .8rem;border-bottom:1px solid var(--line);vertical-align:top}}
td:first-child{{font-family:var(--display);font-weight:700;white-space:nowrap;color:var(--accent)}}
@media (max-width:700px){{.bird{{grid-template-columns:1fr}}}}
</style>
</head>
<body><div class="wrap">
<a class="home" href="/">← aikellogg.com</a>
<h1>BIG SCREEN Birds of the World</h1>
<p class="lede">27 of the world's most beautiful bird songs on the M-VAVE FM-1, ranked from the most exotic, one on each key. Each song is traced from a real recording and sung back by the FM-1 (listen to both, below), with what a birdwatcher wants to know: where the bird lives, how to find it, how rare it is, and its stories.</p>
<p class="note"><b>A preview.</b> This firmware is not available to download yet.</p>
{video}
<h2>How it plays</h2>
<table>
<tr><td>Keys</td><td>The birds, #1 (lowest key) to #27: see it, hear its song</td></tr>
<tr><td>KNOB 1</td><td>Speed ×1, ×½, ×¼, at the same pitch: hear every note</td></tr>
<tr><td>KNOB 2</td><td>One or two octaves down, for the highest notes</td></tr>
<tr><td>ALGORITHM</td><td>Where you are: close up, forest, rainforest, valley, lake at night</td></tr>
<tr><td>SELECT</td><td>The bird's notes, page by page</td></tr>
<tr><td>PLAY</td><td>Dawn chorus: birds sing all around you</td></tr>
<tr><td>GLO</td><td>Who is singing? A bird sings, its picture hidden: press its key</td></tr>
<tr><td>SEL</td><td>SYNTH or REAL: the FM-1's whistles, or the real recording they were traced from (played by FM-1 Big Screen): hear the difference</td></tr>
<tr><td>YOUR BIRD</td><td>In FM-1 Big Screen, Upload bird song: your own recording, traced and sent to the FM-1 as a 28th song</td></tr>
</table>
<h2>The ranking</h2>
<ol class="index">{index}</ol>
{''.join(cards)}
<h2>Credits</h2>
<p class="cred">Photos and the recordings the songs were traced from: Wikimedia Commons (many from xeno-canto), by the people credited under each bird, under CC BY, CC BY-SA, CC0 or public domain; the pictures and traced songs made from CC BY-SA works are shared under CC BY-SA 4.0. Facts: Wikidata (the IUCN Red List status) and the author's notes. Built on fm1-base by Charles Vestal. Made by Patrick Kellogg. Support the Patrick Kellogg Foundation for the Performing Arts: <a href="https://ko-fi.com/aikellogg">ko-fi.com/aikellogg</a></p>
</div></body></html>
'''
open(os.path.join(SITE, 'index.html'), 'w').write(page)
print('site/index.html:', len(cards), 'birds')
