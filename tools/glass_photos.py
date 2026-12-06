#!/usr/bin/env python3
"""Each bird's photo and names for FM-1 Big Screen's spyglass (it shows the bird on show instead of the note):
 - Mac app: <settings>/birds/NN.rgba (256x256 RGBA, raw: the app has no image decoder) and names.json
 - Android app (if a device is given: tools/glass_photos.py 192.168.2.102:5555 ...): NN.jpg + names.json pushed to
   Android/data/com.pfkellogg.fm1mirror/files/birds
names.json: {"1": {"en": ..., "es": ..., "sci": ..., "rank": 1}, ..., "28": YOUR BIRD}."""
import json, os, subprocess, sys, tempfile
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
APPDIR = os.path.expanduser('~/Library/Application Support/FM-1 Mirror/birds'); os.makedirs(APPDIR, exist_ok=True)
birds = json.load(open(os.path.join(ROOT, 'site', 'birds.json')))
names = {str(b['rank']): {'en': b['en'], 'es': b['es'], 'sci': b['sci'], 'rank': b['rank']} for b in birds}
names['28'] = {'en': 'Your bird', 'es': 'Tu pájaro', 'sci': 'uploaded from FM-1 Big Screen', 'rank': 28}
json.dump(names, open(os.path.join(APPDIR, 'names.json'), 'w'), ensure_ascii=False, indent=1)
tmp = tempfile.mkdtemp()
for b in birds:
    r = b['rank']; im = Image.open(os.path.join(ROOT, 'site', 'img', f'{r:02d}.jpg')).convert('RGB')
    s = min(im.size); im = im.crop(((im.width - s) // 2, (im.height - s) // 2, (im.width + s) // 2, (im.height + s) // 2))
    im = im.resize((256, 256), Image.LANCZOS)
    open(os.path.join(APPDIR, f'{r:02d}.rgba'), 'wb').write(im.convert('RGBA').tobytes())
    im.save(os.path.join(tmp, f'{r:02d}.jpg'), quality=88)
json.dump(names, open(os.path.join(tmp, 'names.json'), 'w'), ensure_ascii=False, indent=1)
print(len(birds), 'photos ->', APPDIR)
for dev in sys.argv[1:]:
    d = '/sdcard/Android/data/com.pfkellogg.fm1mirror/files/birds/'
    subprocess.run(['adb', '-s', dev, 'shell', 'mkdir', '-p', d], check=True)
    for f in sorted(os.listdir(tmp)):
        subprocess.run(['adb', '-s', dev, 'push', os.path.join(tmp, f), d + f], check=True, capture_output=True)
    print(dev, ': pushed', len(os.listdir(tmp)), 'files')
