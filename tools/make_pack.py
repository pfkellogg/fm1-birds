#!/usr/bin/env python3
"""The bird pack FM-1 Big Screen downloads (Mac/Windows/Linux and Android, 1.3.52 / 1.6.29 on):
build/birds-pack.zip = NN.ogg (each bird's real recording: the very stretch its song was traced from, Ogg Vorbis ~48 kbps,
from the clips tools/real_clips.py cuts), NN.rgba (256x256 RGBA photo for the desktop app, which has no image decoder),
NN.jpg (the same photo, for Android), names.json, CREDITS.md (author, licence and Commons page of every recording and
photo). Only public domain, CC0, CC BY and CC BY-SA files (tools/fetch.py takes nothing else): checked again here.
Run with a Python that has soundfile + Pillow (~/claude-apps/video-env/bin/python)."""
import glob, io, json, os, re, subprocess, tempfile, zipfile
import numpy as np, soundfile as sf
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
birds = json.load(open(os.path.join(ROOT, 'site', 'birds.json')))
cred = {b['rank']: b for b in json.load(open(os.path.join(ROOT, 'work', 'birds.json')))}
OK = re.compile(r'^(public domain|cc0( 1\.0)?|cc by(-sa)? [1-4]\.\d)$', re.I)
names = {str(b['rank']): {'en': b['en'], 'es': b['es'], 'sci': b['sci'], 'rank': b['rank']} for b in birds}
names['28'] = {'en': 'Your bird', 'es': 'Tu pájaro', 'sci': 'uploaded from FM-1 Big Screen', 'rank': 28}
os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
out = os.path.join(ROOT, 'build', 'birds-pack.zip')
lines = ['# BIG SCREEN BIRDS OF THE WORLD: the bird pack', '',
         "Each bird's real recording (the stretch of song the FM-1's whistles were traced from) and its photo, all from",
         'Wikimedia Commons (many recordings from xeno-canto), by the people named below, under the licence given.',
         'Files made from CC BY-SA works (the cut recordings, the cropped photos) are shared under the same licence.',
         'Names and ranking: Patrick Kellogg (aikellogg.com), MIT. Firmware: github.com/pfkellogg/fm1-birds', '']
skipped, tmp = [], tempfile.mkdtemp()
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for b in birds:
        r = b['rank']; c = cred[r]; a, im = c.get('audio') or {}, c.get('image') or {}
        lines.append(f"## #{r} {b['en']} ({b['sci']})")
        # the recording: the same cut as tools/real_clips.py
        t = json.load(open(os.path.join(ROOT, 'work', 'trace', f'{r:02d}.json')))
        src = glob.glob(os.path.join(ROOT, 'work', 'audio', f'{r:02d}.*'))
        if src and OK.match(a.get('license', '').strip()):
            secs = len(t['f1']) / 200.0 + 0.15
            wav = os.path.join(tmp, f'{r:02d}.wav')
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f"{t['start_s']:.3f}", '-t', f'{secs:.3f}', '-i', src[0], '-af',
                            'afade=t=in:d=0.03,afade=t=out:st=%.2f:d=0.12,loudnorm=I=-18:TP=-2' % max(0, secs - 0.12),
                            '-ac', '1', '-ar', '32000', '-c:a', 'pcm_s16le', wav], check=True)
            x, sr = sf.read(wav); buf = io.BytesIO()
            sf.write(buf, x, sr, format='OGG', subtype='VORBIS', compression_level=0.6)
            z.writestr(f'{r:02d}.ogg', buf.getvalue())
            lines.append(f"- Recording: {a.get('artist') or 'unknown'}, {a['license']}, {a['page']}")
        else:
            skipped.append((r, 'recording', a.get('license'))); lines.append('- Recording: not included')
        if OK.match(im.get('license', '').strip()):
            p = Image.open(os.path.join(ROOT, 'site', 'img', f'{r:02d}.jpg')).convert('RGB')
            s = min(p.size); p = p.crop(((p.width - s) // 2, (p.height - s) // 2, (p.width + s) // 2, (p.height + s) // 2)).resize((256, 256), Image.LANCZOS)
            z.writestr(f'{r:02d}.rgba', p.convert('RGBA').tobytes())
            j = io.BytesIO(); p.save(j, 'JPEG', quality=88); z.writestr(f'{r:02d}.jpg', j.getvalue())
            lines.append(f"- Photo: {im.get('artist') or 'unknown'}, {im['license']}, {im['page']}")
        else:
            skipped.append((r, 'photo', im.get('license'))); lines.append('- Photo: not included')
        lines.append('')
    z.writestr('names.json', json.dumps(names, ensure_ascii=False, indent=1))
    z.writestr('CREDITS.md', '\n'.join(lines))
print(out, os.path.getsize(out), 'bytes; left out:', skipped or 'nothing')
