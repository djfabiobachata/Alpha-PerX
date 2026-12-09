#!/usr/bin/env python3
"""Builds the built-in Alpha PerX sample kit from the Versilian Community Sample Library (CC0).

usage: build_samples.py <path to VCSL checkout> <output folder>

Bongo and campana are real recordings, trimmed and level-matched.
Slap and tip bongo strokes are made from the muted recordings (attack shaping / filtering).
The guira one-shots are sliced from real guira loops by tools/slice_guira.py.
"""
import sys, os, glob
import numpy as np, soundfile as sf
from scipy import signal

SRC, OUT = sys.argv[1], sys.argv[2]
FS = 44100
os.makedirs(OUT, exist_ok=True)
for f in glob.glob(os.path.join(OUT, '*.wav')):
    if not os.path.basename(f).startswith('guira_'): os.remove(f)   # guira: tools/slice_guira.py

def load(rel):
    x, fs = sf.read(os.path.join(SRC, rel), always_2d=True)
    assert fs == FS
    return x.mean(axis=1)

def trim(x, max_len, pre_ms=0.5, floor_db=-60.0, fade_ms=25.0):
    env = np.abs(x); pk = env.max()
    on = int(np.argmax(env > pk * 0.02))
    start = max(0, on - int(FS * pre_ms / 1000))
    x = x[start:]
    above = np.where(np.abs(x) > pk * 10 ** (floor_db / 20))[0]
    end = min(len(x), (above[-1] + 1) if len(above) else len(x), int(FS * max_len))
    x = x[:end].copy()
    fi = min(len(x), int(FS * 0.0004)); x[:fi] *= np.linspace(0, 1, fi)
    fo = min(len(x), int(FS * fade_ms / 1000)); x[-fo:] *= np.linspace(1, 0, fo) ** 2
    return x

def fade_after(x, start_s, len_s):
    a, b = int(FS * start_s), int(FS * (start_s + len_s))
    if a >= len(x): return x
    x = x[:b].copy()
    n = len(x) - a
    x[a:] *= np.linspace(1, 0, n) ** 2
    return x

def hp(x, hz, order=2): return signal.sosfilt(signal.butter(order, hz, 'hp', fs=FS, output='sos'), x)
def lp(x, hz, order=2): return signal.sosfilt(signal.butter(order, hz, 'lp', fs=FS, output='sos'), x)

def speed(x, factor):
    # play faster (pitch and ridge rate up) by resampling
    from fractions import Fraction
    fr = Fraction(1 / factor).limit_denominator(40)
    return signal.resample_poly(x, fr.numerator, fr.denominator)

groups = {}
def add(name, x): groups.setdefault(name, []).append(x)

B = 'Membranophones/Struck Membranophones/Bongos/'
for drum, tag, muted in (('macho', 'BongoH', 'HitMuted1'), ('hembra', 'BongoL', 'HitMuted2')):
    for v in (1, 2, 3):
        for rr in (1, 2):
            add(f'{drum}_open_v{v}', trim(load(f'{B}{tag}_Hit1_v{v}_rr{rr}_Mid.wav'), 0.7))
            add(f'{drum}_mute_v{v}', trim(load(f'{B}{tag}_{muted}_v{v}_rr{rr}_Mid.wav'), 0.35))
    for rr in (1, 2):
        m = trim(load(f'{B}{tag}_{muted}_v3_rr{rr}_Mid.wav'), 0.35)
        t = np.arange(len(m)) / FS
        slap = hp(m, 380) * (1.0 + 2.2 * np.exp(-t / 0.005))       # sharp crack
        slap = fade_after(slap, 0.06, 0.09)
        add(f'{drum}_slap_v3', slap)
        soft = trim(load(f'{B}{tag}_{muted}_v1_rr{rr}_Mid.wav'), 0.2)
        add(f'{drum}_tip_v1', fade_after(lp(soft, 2600), 0.035, 0.05) * 0.6)

C = 'Idiophones/Struck Idiophones/Cowbells/'
for model, tag in ((1, 'Cowbell1'), (2, 'Cowbell2')):
    for v in (2, 3):
        add(f'bell{model}_mouth_v{v}', trim(load(f'{C}{tag}_Normal_v{v}_rr1_Mid.wav'), 0.9))
        add(f'bell{model}_neck_v{v}', trim(load(f'{C}{tag}_Muted_v{v}_rr1_Mid.wav'), 0.5))

# Level matching: each instrument family is normalised as a whole, so velocity layers keep their real balance
def family(name): return name.split('_')[0]
peaks = {}
for name, xs in groups.items():
    peaks[family(name)] = max(peaks.get(family(name), 0), max(np.abs(x).max() for x in xs))
for name, xs in sorted(groups.items()):
    for i, x in enumerate(xs):
        y = x / peaks[family(name)] * 0.89
        sf.write(os.path.join(OUT, f'{name}_rr{i + 1}.wav'), y.astype(np.float32), FS, subtype='PCM_16')
        print(f'{name}_rr{i + 1}.wav  {len(y) / FS * 1000:5.0f} ms  peak {20 * np.log10(np.abs(y).max()):6.1f} dB')
