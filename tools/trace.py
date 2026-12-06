#!/usr/bin/env python3
"""Trace each bird's song from its recording into a small pitch-and-loudness curve the firmware plays back.

  trace.py [RANK ...]      -> work/trace/NN.json (+ NN-orig.wav, NN-synth.wav, NN.png to compare)

Every 5 ms: the strongest whistle (700 Hz - 11 kHz) and how loud it is; a second, independent whistle when the bird
sings two at once; how strong the 2nd and 3rd harmonics are. Then the clearest stretch of song (about 2-6 s).
Birdsong is mostly whistles that slide in pitch, so this keeps the song while the firmware stores a few KB.
"""
import glob, json, os, subprocess, sys
import numpy as np
from scipy.ndimage import median_filter

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(HERE, '..', 'work')
SR, HOP, N = 44100, 220, 1024           # 5 ms frames, 23 ms window
FMIN, FMAX = 700.0, 11000.0
# per bird (by rank): the band its song lives in (Hz), seconds to keep, where to look in the recording (s), whether it
# sings two notes at once, and how far above the noise a note must be (x the noise floor)
CONF = json.load(open(os.path.join(HERE, 'trace.json')))
def conf(r):
    c = {'band': [700, 11000], 'secs': 3.5, 'from': 0, 'to': None, 'two': False, 'snr': 6.0, 'min_ms': 30}
    c.update(CONF.get(str(r), {})); return c

def load(path):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(np.float64)

def stft(x):
    w = np.hanning(N)
    n = 1 + (len(x) - N) // HOP
    fr = np.lib.stride_tricks.as_strided(x, (n, N), (x.strides[0] * HOP, x.strides[0]))
    return np.abs(np.fft.rfft(fr * w, axis=1))

def peak(mag, k):
    """the peak bin k, refined by a parabola through its neighbours -> (frequency in bins, magnitude)"""
    a, b, c = mag[k - 1], mag[k], mag[k + 1]
    la, lb, lc = np.log(a + 1e-12), np.log(b + 1e-12), np.log(c + 1e-12)
    d = 0.5 * (la - lc) / (la - 2 * lb + lc + 1e-12)
    return k + max(-0.5, min(0.5, d)), b

def trace(x, c):
    S = stft(x)
    hz = SR / N
    k0, k1 = int(c['band'][0] / hz), int(c['band'][1] / hz)
    thr = c['snr']
    floor = np.median(S[:, k0:k1], axis=0) + 1e-9           # each bin's noise floor over the whole recording
    snr = S[:, k0:k1] / floor
    T = S.shape[0]
    f1 = np.zeros(T); a1 = np.zeros(T); f2 = np.zeros(T); a2 = np.zeros(T); h2 = []; h3 = []
    prev = None
    for t in range(T):
        row = snr[t]
        k = int(np.argmax(row))
        if row[k] < thr or k == 0 or k >= len(row) - 1:      # nothing above the noise
            prev = None; continue
        if prev is not None:                                  # follow the note: a strong peak near the last one wins
            lo, hi = max(1, int(prev / 1.26)), min(len(row) - 2, int(prev * 1.26) + 1)
            j = lo + int(np.argmax(row[lo:hi + 1]))
            if row[j] >= max(thr, 0.25 * row[k]): k = j
        prev = k
        fb, m = peak(S[t], k + k0)
        f1[t], a1[t] = fb * hz, m
        hb = int(round(2 * fb)); hb3 = int(round(3 * fb))
        if hb < S.shape[1] - 1: h2.append(S[t, hb - 1:hb + 2].max() / m)
        if hb3 < S.shape[1] - 1: h3.append(S[t, hb3 - 1:hb3 + 2].max() / m)
        if not c['two']: continue
        r2 = row.copy()                                     # a second voice: another strong peak, not a harmonic
        for kk in (k, int(round((fb * 2) - k0)), int(round((fb / 2) - k0))):
            r2[max(0, kk - 5):kk + 6] = 0
        j = int(np.argmax(r2))
        if r2[j] > thr and 0 < j < len(row) - 1:
            g, m2 = peak(S[t], j + k0)
            if m2 > 0.35 * m:
                f2[t], a2[t] = g * hz, m2
    return f1, a1, f2, a2, float(np.median(h2)) if h2 else 0.0, float(np.median(h3)) if h3 else 0.0

def clean(f, a, min_frames=6):
    on = a > 0
    for t in range(1, len(on) - 3):                          # bridge 5-15 ms gaps inside a note
        if not on[t] and on[t - 1]:
            for g in (1, 2, 3):
                if t + g < len(on) and on[t + g]:
                    f[t:t + g] = f[t - 1]; a[t:t + g] = a[t - 1] * 0.7; on[t:t + g] = True; break
    t = 0                                                    # notes shorter than min_frames: gone (clicks, insects)
    while t < len(on):
        if on[t]:
            e = t
            while e < len(on) and on[e]: e += 1
            if e - t < min_frames: a[t:e] = 0; f[t:e] = 0
            t = e
        else: t += 1
    fm = median_filter(f, 3); f[:] = np.where(a > 0, fm, 0)
    return f, a

def best_stretch(a1, secs):
    n = int(secs * SR / HOP)
    if len(a1) <= n: return 0, len(a1)
    e = np.convolve((a1 > 0).astype(float) * np.sqrt(a1), np.ones(n), 'valid')
    s = int(np.argmax(e))
    while s > 0 and a1[s] > 0: s -= 1                        # start in a silence, not mid-note
    return s, min(len(a1), s + n)

def synth(f1, a1, f2, a2, h2, h3, sr=SR):
    out = np.zeros(len(f1) * HOP)
    for f, a in ((f1, a1), (f2, a2)):
        fi = np.interp(np.arange(len(out)) / HOP, np.arange(len(f)), f)
        ai = np.interp(np.arange(len(out)) / HOP, np.arange(len(a)), a)
        ph = 2 * np.pi * np.cumsum(fi) / sr
        out += ai * (np.sin(ph) + h2 * np.sin(2 * ph) + h3 * np.sin(3 * ph))
    return out / (np.abs(out).max() + 1e-9) * 0.8

def png(path, x, y):
    import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
    fig, ax = plt.subplots(2, 1, figsize=(10, 5), sharex=True)
    for axx, z, t in ((ax[0], x, 'recording'), (ax[1], y, 'firmware')):
        axx.specgram(z + 1e-7 * np.random.randn(len(z)), NFFT=512, Fs=SR, noverlap=384, cmap='magma')
        axx.set_ylim(0, 10000); axx.set_title(t, fontsize=9)
    fig.tight_layout(); fig.savefig(path, dpi=70); plt.close(fig)

def wav(path, x):
    import soundfile as sf; sf.write(path, x.astype(np.float32), SR)

def main():
    os.makedirs(os.path.join(WORK, 'trace'), exist_ok=True)
    ranks = [int(r) for r in sys.argv[1:]] or sorted(int(os.path.basename(p)[:2]) for p in glob.glob(os.path.join(WORK, 'audio', '*')))
    for r in ranks:
        src = glob.glob(os.path.join(WORK, 'audio', f'{r:02d}.*'))
        if not src: continue
        x = load(src[0])
        c = conf(r)
        t0 = [c['from'], c['to']]
        x = x[int(t0[0] * SR): int(t0[1] * SR) if t0[1] else None]
        x = x - np.convolve(x, np.ones(64) / 64, 'same')       # a gentle high-pass: rumble, wind
        f1, a1, f2, a2, h2, h3 = trace(x, c)
        mf = max(2, int(c['min_ms'] / 5))
        f1, a1 = clean(f1, a1, mf); f2, a2 = clean(f2, a2, mf)
        s, e = best_stretch(a1, c['secs'])
        f1, a1, f2, a2 = (v[s:e].copy() for v in (f1, a1, f2, a2))
        peak_a = max(a1.max(), 1e-9)
        a1 /= peak_a; a2 /= peak_a
        h2, h3 = min(h2, 0.6), min(h3, 0.4)
        y = synth(f1, a1, f2, a2, h2, h3)
        seg = x[s * HOP: e * HOP + N]
        wav(os.path.join(WORK, 'trace', f'{r:02d}-orig.wav'), seg / (np.abs(seg).max() + 1e-9) * 0.8)
        wav(os.path.join(WORK, 'trace', f'{r:02d}-synth.wav'), y)
        png(os.path.join(WORK, 'trace', f'{r:02d}.png'), seg, y)
        voiced = float((a1 > 0).mean()); two = float((a2 > 0).mean())
        json.dump({'rank': r, 'start_s': (s * HOP) / SR + t0[0], 'f1': np.round(f1, 1).tolist(), 'a1': np.round(a1, 3).tolist(),
                   'f2': np.round(f2, 1).tolist(), 'a2': np.round(a2, 3).tolist(), 'h2': round(h2, 3), 'h3': round(h3, 3)},
                  open(os.path.join(WORK, 'trace', f'{r:02d}.json'), 'w'))
        print(f'{r:2d}: {len(f1) * HOP / SR:4.1f} s from {s * HOP / SR + t0[0]:5.1f} s, voiced {voiced:4.0%}, two voices {two:4.0%}, '
              f'h2 {h2:.2f} h3 {h3:.2f}, {np.median(f1[f1 > 0]) if (f1 > 0).any() else 0:5.0f} Hz', flush=True)

if __name__ == '__main__':
    main()
