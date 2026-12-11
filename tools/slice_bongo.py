#!/usr/bin/env python3
"""Slices a two-mic bongo recording (one track for the macho / high drum, one for the
hembra / low drum) into the factory one-shots of Alpha PerX.

usage: slice_bongo.py <output folder> <macho track.wav> <hembra track.wav>

1. Hits are found on both tracks (a "hit" must rise 10 dB and reach the level of the ring
   before it, so flickers in a decaying ring are not counted).
2. Each hit belongs to the drum whose microphone is louder (the other mic hears it ~5-10 dB lower).
3. Only hits with room around them are used: nothing in the 80 ms before, and enough
   time after (open tones 110 ms, other strokes 90-100 ms), so the other drum never bleeds in.
4. Strokes are classified from the sound itself:
     tip  = soft (18 dB under the loudest hits)
     open = loud, keeps ringing (body 40-150 ms > -13 dB relative to the attack)
     mute / slap = loud and short; the brightest 30 % are slaps
5. For each stroke the most typical hits are kept and split into velocity layers by level.
"""
import sys, os, glob
import numpy as np, soundfile as sf
from scipy import signal

OUT, HI, LO = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(OUT, exist_ok=True)

hi, fs = sf.read(HI, always_2d=True); hi = hi.mean(axis=1)
lo, fs2 = sf.read(LO, always_2d=True); lo = lo.mean(axis=1)
assert fs == fs2
n = min(len(hi), len(lo)); hi, lo = hi[:n], lo[:n]
ms = fs // 1000

def env_db(x):
    w = int(fs * 0.002)
    return 20 * np.log10(np.sqrt(np.convolve(x ** 2, np.ones(w) / w, 'same'))[::ms] + 1e-9)

def onsets(e, rise=10, floor=-45, hold=40):
    out, i = [], 12
    while i < len(e):
        if e[i] - e[max(0, i - 12):i - 2].min() > rise and e[i] > floor:
            if e[i:i + 30].max() > e[max(0, i - 100):i - 2].max() - 10:
                out.append(i - 2); i += hold; continue
        i += 1
    return out

eh, el = env_db(hi), env_db(lo)
ev = []
for o in sorted(set(onsets(eh)) | set(onsets(el))):
    if not ev or o - ev[-1] >= 12: ev.append(o)
ev = np.array(ev)

hits = []
for o in ev:
    ph, pl = eh[o:o + 25].max(), el[o:o + 25].max()
    if abs(ph - pl) < 3: continue                      # both drums at once: skip
    drum = 'macho' if ph > pl else 'hembra'
    x = hi if drum == 'macho' else lo
    s = o * ms
    seg = x[s:s + int(0.2 * fs)]
    if len(seg) < int(0.2 * fs): continue
    pk = np.abs(seg[:int(0.03 * fs)]).max()
    st = s - 200 + int(np.argmax(np.abs(x[s - 200:s + 1500]) > pk * 0.1))
    seg = x[st:st + int(0.2 * fs)]
    e1 = (seg[:int(0.03 * fs)] ** 2).sum(); e2 = (seg[int(0.04 * fs):int(0.15 * fs)] ** 2).sum()
    sp = np.abs(np.fft.rfft(seg[:int(0.03 * fs)] * np.hanning(int(0.03 * fs)), 4096))
    fr = np.fft.rfftfreq(4096, 1 / fs)
    nxt = ev[ev > o + 5]; prv = ev[ev < o - 5]
    hits.append(dict(drum=drum, start=st, pk=20 * np.log10(pk), body=10 * np.log10(e2 / e1 + 1e-9),
                     cen=(sp * fr).sum() / sp.sum(),
                     next=(nxt[0] - o) if len(nxt) else 999, prev=(o - prv[-1]) if len(prv) else 999))

def cut(h, max_s, fade_s):
    x = hi if h['drum'] == 'macho' else lo
    a = max(0, h['start'] - int(0.0005 * fs))
    b = a + int(min(max_s, (h['next'] - 6) / 1000.0) * fs)
    y = x[a:b].copy()
    pk = np.abs(y).max()
    above = np.where(np.abs(y) > pk * 10 ** (-55 / 20))[0]
    y = y[:above[-1] + 1]
    fi = int(0.0004 * fs); y[:fi] *= np.linspace(0, 1, fi)
    fo = min(len(y), int(fade_s * fs)); y[-fo:] *= np.linspace(1, 0, fo) ** 2
    return y

def typical(hs, count):
    if len(hs) <= count: return hs
    c = np.array([[h['cen'], h['body']] for h in hs]); med = np.median(c, axis=0); sd = c.std(axis=0) + 1e-9
    d = (((c - med) / sd) ** 2).sum(axis=1)
    return [hs[i] for i in np.argsort(d)[:count]]

def write(drum, stroke, hs, layers):
    hs = sorted(hs, key=lambda h: h['pk'])
    groups = np.array_split(np.arange(len(hs)), layers) if len(hs) >= layers else [np.arange(len(hs))]
    first_layer = {1: 2, 2: 2, 3: 1}[len(groups)]
    for g_i, g in enumerate(groups):
        for r, i in enumerate(g):
            h = hs[i]
            y = cut(h, 0.45 if stroke == 'open' else 0.25, 0.04 if stroke == 'open' else 0.02)
            v = first_layer + g_i
            sf.write(os.path.join(OUT, f'{drum}_{stroke}_v{v}_rr{r + 1}.wav'), y.astype(np.float32), fs, subtype='PCM_16')

for f in glob.glob(os.path.join(OUT, 'macho_*.wav')) + glob.glob(os.path.join(OUT, 'hembra_*.wav')): os.remove(f)
for drum in ('macho', 'hembra'):
    G = [h for h in hits if h['drum'] == drum and h['body'] < 5 and h['prev'] >= 80]
    ref = np.percentile([h['pk'] for h in G], 97)
    tip = [h for h in G if h['pk'] < ref - 18 and h['next'] >= 90]
    opn = [h for h in G if h['pk'] > ref - 12 and h['body'] > -13 and h['next'] >= 110]
    sho = sorted([h for h in G if h['pk'] > ref - 12 and h['body'] <= -13 and h['next'] >= 100], key=lambda h: h['cen'])
    k = int(len(sho) * 0.7)
    mute, slap = sho[:k], sho[k:]
    print(f'{drum}: {len(G)} usable hits -> open {len(opn)}, mute {len(mute)}, slap {len(slap)}, tip {len(tip)}')
    opn = sorted(opn, key=lambda h: -h['next'])[:18]    # the ones that ring longest
    write(drum, 'open', typical(opn, 9), 3)
    write(drum, 'mute', typical(mute, 9), 3)
    write(drum, 'slap', typical(slap, 6), 2)
    write(drum, 'tip',  typical(tip, 4), 1)
for f in sorted(glob.glob(os.path.join(OUT, 'macho_*.wav')) + glob.glob(os.path.join(OUT, 'hembra_*.wav'))):
    i = sf.info(f); print(os.path.basename(f), f'{i.duration * 1000:.0f} ms')
