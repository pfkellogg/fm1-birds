#!/usr/bin/env python3
"""README.md: the firmware, its controls, how the songs are made, and every bird with its photo's and recording's
credit (work/birds.json)."""
import json, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
birds = json.load(open(os.path.join(ROOT, 'site', 'birds.json')))
cred = {b['rank']: b for b in json.load(open(os.path.join(ROOT, 'work', 'birds.json')))}
ST = {'LC': 'Least Concern', 'NT': 'Near Threatened', 'VU': 'Vulnerable', 'EN': 'Endangered', 'CR': 'Critically Endangered'}
def c(x):
    if not x: return '(none yet)'
    return f"[{(x.get('artist') or 'unknown').replace('|', '/')[:60]}]({x['page']}), {x.get('license', '')}"
rows = '\n'.join(f"| {b['rank']} | **{b['en']}** · {b['es']} · *{b['sci']}* | {ST.get(b['iucn'], b['iucn'])}; {b['rare']} | {c(cred.get(b['rank'], {}).get('image'))} | {c(cred.get(b['rank'], {}).get('audio'))} |" for b in birds)
md = f"""# BIG SCREEN BIRDS OF THE WORLD

**27 of the world's most beautiful bird songs on the M-VAVE FM-1, ranked from the most exotic, one on each key**, with
what a birdwatcher wants to know: a picture, the names in English, Spanish and Latin, where it lives, its habitat, how to
find it, how rare it is (the IUCN Red List, and in plain words), and its stories.

**Private for now:** shown on [aikellogg.com/birds](https://aikellogg.com/birds/) and in the video
[youtu.be/bZs1iWKyf0Q](https://youtu.be/bZs1iWKyf0Q), not available to download or install yet. Not on The Firmware Hub.

![The FM-1's screen](docs/img/screen-playing.png)

## Play it

| Control | What it does |
|---|---|
| Keys | The birds, #1 (lowest key) to #27: see it, hear its song |
| OCT- / OCT+ | The bird before / after, and its song (after #27: YOUR BIRD) |
| PRESETS | Look through the birds without a sound |
| SELECT | The bird's notes, page by page: why it ranks here, where, habitat, how to find it, how rare, facts, its names (they also turn by themselves) |
| ALGORITHM | Where you are: close up, forest, rainforest, valley (an echo), lake at night |
| KNOB 1 | Speed ×1, ×½, ×¼, **at the same pitch**: hear every note |
| KNOB 2 | One or two octaves down: hear the highest notes |
| KNOB 3 / KNOB 4 | How much of the place / tone (pure, as traced, bright) |
| FX | Loop |
| REC | The song again |
| PLAY | **Sanctuary**: endless, soothing birdsong to work by, as if your house stood in a bird sanctuary. The gentle singers (thrushes, robin, blackbird) come most often, the loud ones seldom and far away; sometimes one answers another; quiet spells between; never the same bird twice running; at most three at once. The screen shows who is singing. PLAY again: it fades away |
| SEQ | Dawn chorus: birds sing all around you, one after another, the screen following each singer |
| GLO | Who is singing? A bird sings, its picture hidden: press its key (three tries) |
| SEL | SOUND: SYNTH (the FM-1's whistles) or REAL (FM-1 Big Screen plays the recording they were traced from) |
| HOME | The ranking, all 27 |
| SAVE | Keeps the settings |

## How the songs are made

Birdsong is mostly whistles that slide in pitch. `tools/trace.py` follows the strongest whistle in a real recording every
5 ms (and a second one when the bird sings two notes at once, as the wood thrush and the tūī do), drops clicks and
insects, and keeps the clearest few seconds: a pitch and a loudness every 5 ms, a few KB a song. The FM-1 sings it back
as pure tones with a little of their harmonics (`app/birds.c`), so it can slow a song down without changing its pitch.
**SEL** plays the real recording instead (in FM-1 Big Screen), the same stretch, to hear the difference.

**YOUR BIRD:** in FM-1 Big Screen, **Upload bird song…** traces any recording the same way and sends it to the FM-1
(`F0 7D 'F' 'S' 09`: BEGIN, DATA, END with a checksum), which keeps it as a 28th song (up to 6 s; the store's
OBJ_USER). REAL asks the app for `F0 7D 'F' 'S' 08 n F7`.

**The spyglass shows the bird:** in FM-1 Big Screen (Mac and Android), the spyglass shows the bird on show (its photo,
rank and English and Spanish names) instead of the note. The firmware says which bird with `F0 7D 'F' 'S' 0A b F7`
(b 0..26 by rank, 27 YOUR BIRD; never during the quiz, until the bird is found); with an older build the key tapped on
the app's Lights strip stands in. `tools/glass_photos.py [adb devices…]` puts the photos and names.json where the apps
look (the Mac's settings folder; Android/data/com.pfkellogg.fm1mirror/files/birds).

## Building

    python3 tools/fetch.py          # facts, photos, recordings (Wikidata, Wikimedia Commons), with their licences
    python3 tools/alt.py            # second choices (tools/pick.json)
    python3 tools/trace.py          # the songs (per-bird settings: tools/trace.json)
    python3 tools/make_songs.py && python3 tools/build_photos.py && python3 tools/make_info.py
    python3 base/tools/build.py app (--host)
    python3 tools/real_clips.py && python3 tools/render_audio.py && python3 tools/make_page.py   # REAL clips, the page

## The birds, and credits

| # | Bird | How rare | Photo | Song traced from |
|---|---|---|---|---|
{rows}

Photos and recordings: Wikimedia Commons (many recordings from xeno-canto), by the people above, under CC BY, CC BY-SA,
CC0 or public domain. The pictures (`app/photos.c`) and traced songs (`app/songs.c`) made from CC BY-SA works are CC
BY-SA 4.0; the code is MIT. Conservation status: the IUCN Red List, through Wikidata. Built on
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). Made by Patrick Kellogg
([aikellogg.com](https://aikellogg.com)).
"""
open(os.path.join(ROOT, 'README.md'), 'w').write(md)
print('README.md')
