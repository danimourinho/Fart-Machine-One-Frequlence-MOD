#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""How well real instruments are tracked, through the built plugin.

    PB_SO=... PB_HOST=... python3 tests/test_recordings.py <tonejs-instruments>/samples

The recordings are https://github.com/nbrosowsky/tonejs-instruments (CC BY 3.0); not included. Needs ffmpeg."""
import glob, os, re, subprocess, sys
import numpy as np
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plugin import run, hits
from lv2test import check, done

SR, NAMES = 48000, ['C', 'Cs', 'D', 'Ds', 'E', 'F', 'Fs', 'G', 'Gs', 'A', 'As', 'B']


def load(folder, low, high):
    notes = {}
    for f in glob.glob(os.path.join(sys.argv[1], folder, '*.wav')):
        name, octave = re.match(r'([A-G]s?)(\d)', os.path.basename(f)).groups()
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'], stdout=subprocess.PIPE, check=True).stdout
        x = np.frombuffer(raw, np.float32)
        start = np.argmax(np.abs(x) > 0.03 * np.abs(x).max())
        notes[12 * (int(octave) + 1) + NAMES.index(name)] = x[max(0, start - 48):] / np.abs(x).max()
    return {k: notes[k] for k in sorted(notes) if low <= k <= high}


def phrase(bank, notes, gap, overlap):
    rng = np.random.default_rng(0)
    x = rng.normal(0, 1e-4, int((0.3 + gap * len(notes) + 0.5) * SR))
    for i, n in enumerate(notes):
        at = int((0.3 + i * gap) * SR)
        y = bank[n][:int((gap + overlap) * SR)].copy()
        y[-240:] *= np.linspace(1, 0, 240)
        x[at:at + len(y)] += y[:len(x) - at] * 0.1 * rng.uniform(0.5, 1)
    return x


def score(job):
    label, bank, bass, notes, gap, overlap, need = job
    h = hits(run(phrase(bank, notes, gap, overlap), instrument=bass, reverb=0)[1])
    first = [next(((t - 0.3 - i * gap, n) for t, n, _ in h if 0 <= t - 0.3 - i * gap < gap), None) for i in range(len(notes))]
    right = [f[0] * 1000 for f, n in zip(first, notes) if f and f[1] % 12 == n % 12]
    return label, need, 100 * len(right) / len(notes), len(h) - sum(f is not None for f in first), len(notes), np.median(right), np.percentile(right, 90)


jobs = []
for folder, bass, low, high, need in (('guitar-electric', 0, 38, 84, 99), ('bass-electric', 1, 28, 67, 94), ('guitar-acoustic', 0, 38, 84, 85)):
    bank = load(folder, low, high)
    mixed = [int(n) for n in np.random.default_rng(1).permutation(list(bank) * 3)]
    jobs += [('%s, mixed notes, 2.5 a second' % folder, bank, bass, mixed, 0.4, 0, need),
             ('%s, mixed notes, 6.7 a second' % folder, bank, bass, mixed, 0.15, 0, need),
             ('%s, each note repeated, 6.7 a second' % folder, bank, bass, [n for n in bank for _ in range(5)], 0.15, 0, need),
             ('%s, notes overlapping by 60 ms' % folder, bank, bass, mixed, 0.3, 0.06, need - 12)]
with ThreadPoolExecutor(4) as pool:
    for label, need, right, extra, count, median, slow in pool.map(score, jobs):
        check(label, right >= need, '%.0f%% right of %d, %d extra, heard after %.0f ms (90%% within %.0f)' % (right, count, extra, median, slow))
done()
