#!/usr/bin/env python3
"""Each bird's real recording, cut to the very stretch its song was traced from (work/trace/NN.json start_s, length):
 - for FM-1 Big Screen's REAL (SEL on the FM-1): <settings>/birds/NN.wav (32 kHz mono), installed on this Mac
 - for the guide page: site/audio/NN-real.mp3
The recordings are their recordists' (credited on the page and in the README): CC BY, CC BY-SA, CC0, public domain."""
import glob, json, os, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
APPDIR = os.path.expanduser('~/Library/Application Support/FM-1 Mirror/birds')
os.makedirs(APPDIR, exist_ok=True); os.makedirs(os.path.join(ROOT, 'site', 'audio'), exist_ok=True)
n = 0
for t in sorted(glob.glob(os.path.join(ROOT, 'work', 'trace', '[0-9][0-9].json'))):
    r = int(os.path.basename(t)[:2]); d = json.load(open(t))
    src = glob.glob(os.path.join(ROOT, 'work', 'audio', f'{r:02d}.*'))
    if not src: continue
    start, secs = d['start_s'], len(d['f1']) / 200.0 + 0.15
    af = 'afade=t=in:d=0.03,afade=t=out:st=%.2f:d=0.12,loudnorm=I=-18:TP=-2' % max(0, secs - 0.12)
    base = ['ffmpeg', '-v', 'error', '-y', '-ss', f'{start:.3f}', '-t', f'{secs:.3f}', '-i', src[0], '-af', af, '-ac', '1']
    subprocess.run(base + ['-ar', '32000', '-c:a', 'pcm_s16le', os.path.join(APPDIR, f'{r:02d}.wav')], check=True)
    subprocess.run(base + ['-ar', '44100', '-b:a', '112k', os.path.join(ROOT, 'site', 'audio', f'{r:02d}-real.mp3')], check=True)
    n += 1
print(n, 'real clips ->', APPDIR, 'and site/audio')
