#!/usr/bin/env python3
"""The FM-1's own song of each bird, from the simulator (app/build/host): site/audio/NN.mp3 (forest, x1). Run
tools/build.py app --host first."""
import json, os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
OUT = os.path.join(ROOT, 'site', 'audio'); TMP = os.path.join(ROOT, 'work', 'render'); os.makedirs(OUT, exist_ok=True); os.makedirs(TMP, exist_ok=True)
sys.path.insert(0, HERE)
lines = ['wait 600']
for r in range(1, 28):
    p = os.path.join(ROOT, 'work', 'trace', f'{r:02d}.json')
    if not os.path.exists(p): continue
    secs = len(json.load(open(p))['f1']) / 200.0
    lines += [f'wav b{r:02d}.wav', f'key {r - 1} down 110', 'wait 100', f'key {r - 1} up', f'wait {int(secs * 1000) + 1400}', 'wavstop']
open(os.path.join(TMP, 'render.txt'), 'w').write('\n'.join(lines) + '\n')
subprocess.run([os.path.join(ROOT, 'app', 'build', 'host', 'birds-of-the-world_host'), os.path.join(TMP, 'render.txt'), TMP], check=True, capture_output=True)
for f in sorted(os.listdir(TMP)):
    if f.endswith('.wav'):
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', os.path.join(TMP, f), '-af', 'loudnorm=I=-18:TP=-2', '-ac', '2', '-b:a', '128k',
                        os.path.join(OUT, f[1:3] + '.mp3')], check=True)
print(len([f for f in os.listdir(OUT) if f.endswith('.mp3')]), 'songs in site/audio')
