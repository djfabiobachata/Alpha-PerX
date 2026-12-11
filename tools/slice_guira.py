#!/usr/bin/env python3
"""Slices güira loops (solo güira, dry) into the factory one-shots of Alpha PerX.

usage: slice_guira.py <output folder> loop1.wav [loop2.wav ...]

Every stroke is found by its attack in the high band, then classified:
  long  = the scrape stays within 18 dB of its peak for more than 130 ms
  short = sustain under 80 ms and at least 100 ms of free decay before the next stroke
Shorts are split into three velocity layers by peak level, longs into two.
"""
import sys, os, glob
import numpy as np, soundfile as sf
from scipy import signal

OUT, LOOPS = sys.argv[1], sys.argv[2:]
os.makedirs(OUT, exist_ok=True)

def strokes(path):
    x, fs = sf.read(path, always_2d=True)
    m = x.mean(axis=1)
    hpm = signal.sosfilt(signal.butter(2, 2000, 'hp', fs=fs, output='sos'), m)
    hop, w = int(fs * 0.001), int(fs * 0.002)
    edb = 20 * np.log10(np.sqrt(np.convolve(hpm ** 2, np.ones(w) / w, 'same'))[::hop] + 1e-9)
    ons, i = [], 8
    while i < len(edb):
        if edb[i] - edb[max(0, i - 12):i - 2].min() > 9 and edb[i] > -42:
            ons.append(i - 2); i += 35
        else:
            i += 1
    out = []
    for k, o in enumerate(ons):
        nxt = ons[k + 1] if k + 1 < len(ons) else len(edb)
        seg = edb[o:nxt]; pk = seg[:20].max()
        above = np.where(seg > pk - 18)[0]
        s0 = max(0, o * hop - int(0.004 * fs)); s1 = min(len(m), o * hop + int(0.02 * fs))
        lp = np.abs(m[s0:s1]).max()
        st = s0 + int(np.argmax(np.abs(m[s0:s1]) > lp * 0.08))
        # a scrape that starts softly: its real start is earlier than the detected attack
        pre = edb[max(0, o - 60):o]
        soft_start = len(pre) > 0 and pre.max() > pk - 14
        out.append(dict(m=m, fs=fs, start=st, end=min(len(m), nxt * hop) - int(0.003 * fs), gap=nxt - o,
                        sus=int(above[-1]) if len(above) else 0, peak=float(lp), soft_start=soft_start))
    return out

def cut(h, max_s, fade_s):
    m, fs = h['m'], h['fs']
    a = max(0, h['start'] - int(0.0005 * fs))
    b = min(h['end'], a + int(max_s * fs))
    y = m[a:b].copy()
    fi = int(0.0004 * fs); y[:fi] *= np.linspace(0, 1, fi)
    fo = min(len(y), int(fade_s * fs)); y[-fo:] *= np.linspace(1, 0, fo) ** 2
    return y, fs

hits = [h for p in LOOPS for h in strokes(p)]
longs = [h for h in hits if h['sus'] > 130 and not h['soft_start']]
shorts = [h for h in hits if h['sus'] < 80 and h['gap'] >= 100]

def layers(hs, n, per):
    hs = sorted(hs, key=lambda h: h['peak'])
    groups = np.array_split(np.arange(len(hs)), n)
    res = []
    for g in groups:
        pick = np.unique(np.linspace(0, len(g) - 1, min(per, len(g))).round().astype(int))
        res.append([hs[g[i]] for i in pick])
    return res

for f in glob.glob(os.path.join(OUT, 'guira_*.wav')): os.remove(f)
for v, grp in enumerate(layers(shorts, 3, 6)):
    for r, h in enumerate(grp):
        y, fs = cut(h, 0.17, 0.03)
        sf.write(os.path.join(OUT, f'guira_short_v{v + 1}_rr{r + 1}.wav'), y.astype(np.float32), fs, subtype='PCM_16')
for v, grp in enumerate(layers(longs, 2, 6)):
    for r, h in enumerate(grp):
        y, fs = cut(h, 0.30, 0.02)
        sf.write(os.path.join(OUT, f'guira_long_v{v + 2}_rr{r + 1}.wav'), y.astype(np.float32), fs, subtype='PCM_16')
print(f'{len(hits)} strokes found: {len(shorts)} clean shorts, {len(longs)} longs')
for f in sorted(glob.glob(os.path.join(OUT, 'guira_*.wav'))):
    i = sf.info(f); print(os.path.basename(f), f'{i.duration * 1000:.0f} ms')
