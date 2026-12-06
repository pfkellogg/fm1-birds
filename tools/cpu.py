"""cpu.py: BIG SCREEN BIRDS OF THE WORLD's processor cost in Joakim Eriksson's FM-1 emulator (FM1_STRICT: real cycles):
six birds at once over USB MIDI (a note plays the bird of that key: note 53 + key), three of them singing two whistles,
in the rainforest; the clock lowered until the sound breaks up. Prints the lowest clock that keeps up."""
import os, re, subprocess, tempfile
EMU = os.path.expanduser('~/claude-apps/ref/fm1-emu/target/release/fm1-live')
FW = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'app', 'build', 'birds-of-the-world.fwsc')
KEYS = [3, 11, 17, 0, 13, 22]                    # wood thrush, tui, veery (two whistles), wren, piha, cardinal
def run(mhz, ms):
    sends = [f'{3000 + 20 * i}:90{53 + k:02X}64' for i, k in enumerate(KEYS)]
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, FM1_STRICT='1', FM1_NO_PLAY='1', FM1_USB_SEND=';'.join(sends), FM1_USB_WAV=f'{tmp}/u.raw')
        r = subprocess.run([EMU, '--fwsc', FW, '--mhz', str(mhz), '--usb', '--shot', str(ms)], env=env, capture_output=True,
                           text=True, timeout=1200, cwd=tmp)
        m = re.search(r'starved: (\d+)', r.stdout)
        return int(m[1]) if m else None
def held(mhz):
    a, b = run(mhz, 3400), run(mhz, 5600)
    return None if a is None or b is None else b - a
h = held(240)
print(f'six birds, 240 MHz: breakups while singing {h}', flush=True)
lo, hi = 20, 240
if h is not None and h < 3:
    while hi - lo > 6:
        mid = (lo + hi) // 2
        h = held(mid)
        hi, lo = (mid, lo) if h is not None and h < 3 else (hi, mid)
    print(f'keeps up from {hi} MHz = {round(100 * hi / 240)}% of the FM-1')
