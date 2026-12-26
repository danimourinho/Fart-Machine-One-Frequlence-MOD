#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The built plugin, played with synthetic strings. Run by tools/check.sh on each build.
tests/test_recordings.py does the same with real guitars and basses."""
import sys, os
import numpy as np
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from plugin import run, hits, SOUNDS, NOTES, DEFAULTS, BLOCK
from lv2test import check, db, done, max_step, rms

DRY = dict(reverb=0, delay=0)


def pluck(midi, seconds, sr, level=0.1):
    """A string: slightly stretched harmonics, the high ones fading first. midi may be an array."""
    t = np.arange(int(seconds * sr)) / sr
    f = 440 * 2 ** ((np.broadcast_to(np.asarray(midi, float), t.shape) - 69) / 12)
    turns, y = np.cumsum(f) / sr, np.zeros(len(t))
    for h in range(1, 13):
        if h * f.max() < 0.45 * sr:
            y += np.sin(2 * np.pi * (h * (1 + 0.00005 * h * h) * turns + 0.17 * h * h)) * np.sin(np.pi * h * 0.18) / h * np.exp(-t * (0.8 + 0.5 * h))
    return y / np.abs(y).max() * level * np.minimum(1, t / 0.003) * np.minimum(1, t[::-1] / 0.004)


def line(notes, gap, sr=48000, level=0.1, hiss=5e-5):
    """One note after the other from 0.2 s, each ending as the next begins."""
    x = np.random.default_rng(1).normal(0, hiss, int((0.2 + gap * len(notes) + 0.4) * sr))
    for i, n in enumerate(notes):
        y, at = pluck(n, gap, sr, level), int((0.2 + i * gap) * sr)
        x[at:at + len(y)] += y
    return x


def played(trace, sr=48000): return [n for _, n, _ in hits(trace, sr)]
def delays(trace, gap, sr=48000): return [((t - 0.2) % gap) * 1000 for t, _, _ in hits(trace, sr)]


def tracking():
    guitar, bass = list(range(38, 87, 3)), list(range(28, 68, 3))
    jobs = [(guitar, 0, sr) for sr in (44100, 48000, 96000)] + [(bass, 1, sr) for sr in (44100, 48000, 96000)]
    with ThreadPoolExecutor(3) as pool:
        out = list(pool.map(lambda j: run(line(j[0], 0.3, j[2]), j[2], instrument=j[1], **DRY)[1], jobs))
    for (notes, inst, sr), t in zip(jobs, out):
        d = delays(t, 0.3, sr)
        check('%s: every note once and right at %d Hz' % (('guitar', 'bass')[inst], sr), played(t, sr) == notes, str(played(t, sr)))
        check('  within %d ms' % (110 if inst else 60), max(d) < (110 if inst else 60), 'median %.0f, slowest %.0f ms' % (np.median(d), max(d)))


tracking()

_, t = run(line(range(60, 72), 0.3), **DRY)
check('each of the twelve notes plays its own sound', [s for _, _, s in hits(t)] == SOUNDS, str(hits(t)))
check('the same note plays the same sound in every octave',
      {s for _, _, s in hits(run(line([40, 52, 64, 76], 0.3), **DRY)[1])} == {SOUNDS[4]})
_, t = run(line([64, 65, 64, 65], 0.3), note_e=9, note_f=0, **DRY)
check('a note can be given another sound, or none', [(n, s) for _, n, s in hits(t)] == [(64, 9), (64, 9)], str(hits(t)))
check('a silent note is still shown', 65 in t['note'])
_, t = run(line([64, 64], 0.5), events=[(0.5, 'note_e', 1)], **DRY)
check('changing a sound while playing works', [s for _, _, s in hits(t)] == [3, 1])

_, t = run(line([52] * 12, 0.15), **DRY)
check('the same note picked again plays again, 12 times in 1.8 s', played(t) == [52] * 12, str(len(hits(t))))
time = np.arange(2 * 48000) / 48000
for name, bend, want in (('vibrato is one note', 57 + 0.35 * np.sin(2 * np.pi * 5.5 * time), [57]),
                         ('a hammer-on and pull-off are new notes', 57 + 2 * (time > 0.6) - 2.0 * (time > 1.1), [57, 59, 57]),
                         ('a long note plays once', 45, [45])):
    x = np.r_[np.zeros(9600), pluck(bend, 2, 48000)]
    check(name, played(run(x, **DRY)[1]) == want, str(hits(run(x, **DRY)[1])))

quiet = line([52, 57], 0.4, level=10 ** (-50 / 20))
check('Sensitivity decides what counts as playing', played(run(quiet, sensitivity=50)[1]) == [] and played(run(quiet, sensitivity=90)[1]) == [52, 57])
y, _ = run(line([52], 1.2, level=0.1), **DRY)
soft, _ = run(line([52], 1.2, level=0.02), **DRY)
check('picking harder is louder', 3 < db(rms(y)) - db(rms(soft)) < 14, '%.1f dB' % (db(rms(y)) - db(rms(soft))))
hum = 0.002 * np.sin(2 * np.pi * 50 * time) + np.random.default_rng(2).normal(0, 3e-4, len(time))
y, t = run(hum)
check('hum and hiss play nothing', not hits(t) and np.abs(y).max() == 0 and t['signal'].max() == 0)

# --- tuning: the recording itself, played slower towards C and faster towards B
LENGTH = [25026, 13671, 5954, 25358, 7312, 13671, 9646, 8624, 6160, 10224]     # samples at 22050 Hz
GAP = 1.8


def pads(tuning, sr=48000):
    """Presses the ten pads with a tuning; returns each one's sound."""
    ev = [e for i in range(10) for e in ((0.1 + GAP * i, 'pad', i + 1 + 10 * tuning), (0.15 + GAP * i, 'pad', 0))]
    y, t = run(np.zeros(int((GAP * 10 + 0.2) * sr)), sr, events=ev, **DRY)
    starts = [int(round(h[0] * sr / BLOCK)) * BLOCK for h in hits(t, sr)]
    return [y[a:a + int((GAP - 0.05) * sr), 0].astype(float) for a in starts]


def like(y, original, speed):
    """How well y equals the original played at a speed: 1 = the same waveform."""
    want = np.interp(np.arange(len(y)) * speed, np.arange(len(original)), original, right=0)
    return np.dot(y, want) / np.sqrt(np.dot(y, y) * np.dot(want, want))


with ThreadPoolExecutor(3) as pool:
    outs = list(pool.map(pads, range(13)))
check('F#, the middle of the scale, is the recording untouched', all(np.array_equal(a, b) for a, b in zip(outs[7], outs[0])))
match = [like(outs[k][i], outs[0][i], 2 ** ((k - 7) / 12)) for k in range(1, 13) for i in range(10)]
check('every other tuning is that recording, a semitone apart from C to B', min(match) > 0.99, 'least alike %.4f' % min(match))
level = [db(np.abs(outs[k][i]).max() / np.abs(outs[0][i]).max()) for k in range(1, 13) for i in range(10)]
check('at the same level', max(map(abs, level)) < 0.5, '%.2f to %.2f dB' % (min(level), max(level)))
ends = [np.nonzero(np.abs(outs[k][i]) > 1e-7)[0][-1] / 48000 / (LENGTH[i] / 22050 / 2 ** ((k - 7) / 12)) for k in (1, 12) for i in range(10)]
check('and all of it is played', 0.97 < min(ends) and max(ends) < 1.01, '%.3f to %.3f' % (min(ends), max(ends)))
for sr in (44100, 96000):
    a, b = pads(0, sr), pads(1, sr)
    check('the same at %d Hz' % sr, min(like(b[i], a[i], 2 ** -0.5) for i in range(10)) > 0.99)


def first(x, **controls):
    y, t = run(x, **dict(DRY, **controls))
    a = int(hits(t)[0][0] * 48000) - BLOCK                  # the hit started somewhere in this block
    return y[a:a + 60000, 0].astype(float)


def shifted(y, sound, tuning):
    """Is y this sound in this tuning? Finds where it starts, then compares."""
    want = outs[tuning][sound - 1][:20000]
    return max(np.dot(y[o:o + 20000], want) / np.sqrt(np.dot(want, want) * np.dot(y[o:o + 20000], y[o:o + 20000])) for o in range(2 * BLOCK + 1)) > 0.99


check('TRUMP on C is TRUMP tuned to C', shifted(first(line([48], 1.2), note_c=2), 2, 1))
check('in every octave', shifted(first(line([72], 1.2), note_c=2), 2, 1))
check('tuned to G if that is chosen', shifted(first(line([48], 1.2), note_c=2, tune_c=8), 2, 8))
check('and as recorded with ORIGINAL', shifted(first(line([48], 1.2), note_c=2, tune_c=0), 2, 0))
y, t = run(np.r_[line([48], 0.5), np.zeros(5 * 48000)], events=[(0.1, 'rec', 1), (1.9, 'rec', 0)], note_c=2, **DRY)
at = [int(h[0] * 48000) - BLOCK for h in hits(t)]
check('the loop keeps the tuning', len(at) == 3 and all(shifted(y[a:a + 60000, 0].astype(float), 2, 1) for a in at))

# --- the instrument's own sound, and bypass
x = line([52, 57, 62], 0.4)
y, _ = run(x, lv2_enabled=0)
check('switched off, the instrument passes through untouched', np.array_equal(y[:, 0], np.float32(x)) and np.array_equal(y[:, 1], np.float32(x)))
_, t = run(x, lv2_enabled=0, events=[(0.5, 'fart', 1)])
check('and nothing else plays', t['hit'].max() == 0)
y, t = run(x, dry=100, **dict.fromkeys(NOTES, 0))
check('Dry at 100% is the instrument at unity', np.abs(y[:, 0] - x).max() < 1e-6)
z, _ = run(x, dry=0, **dict.fromkeys(NOTES, 0))
check('Dry at 0% leaves it out', np.abs(z).max() == 0)
tone = np.r_[np.zeros(4800), 0.1 * np.sin(2 * np.pi * 220 * time)]
y, _ = run(tone, events=[(0.8, 'lv2_enabled', 0), (1.4, 'lv2_enabled', 1)], **dict.fromkeys(NOTES, 0))
check('switching fades, no click', max_step(y[:, 0]) < 1.2 * max_step(tone), '%.5f vs %.5f' % (max_step(y[:, 0]), max_step(tone)))

# --- MIDI
def keys(notes, velocity=127, channel=0, hold=0.1):
    """(second, note) pairs as note-ons and note-offs."""
    return sorted(m for t, n in notes for m in ((t, 0x90 + channel, n, velocity), (t + hold, 0x80 + channel, n, 0)))


silence = np.zeros(3 * 48000)
_, t = run(np.zeros(14 * 48000), midi=keys([(0.1 + 0.1 * n, n) for n in range(128)]))
check('all 128 MIDI notes play the sound set for them', [(n, s) for _, n, s in hits(t)] == [(n, SOUNDS[n % 12]) for n in range(128)])
y, t = run(silence, midi=keys([(0.1, 48)]), note_c=2, **DRY)
start = int(0.1 * 48000)
check('TRUMP on C is tuned to C from a keyboard too, on the exact sample',
      np.dot(y[start:start + 20000, 0], outs[1][1][:20000]) > 0.99 * np.linalg.norm(y[start:start + 20000, 0]) * np.linalg.norm(outs[1][1][:20000]) and not y[:start].any())
late, _ = run(silence, midi=keys([(0.1 + 37 / 48000, 48)]), note_c=2, **DRY)
check('wherever in the block it falls', np.abs(late[start + 37:start + 40037] - y[start:start + 40000]).max() < 1e-6)
_, t = run(silence, midi=keys([(0.1, 60), (0.4, 62)]), note_c=0, note_d=9)
check('a note that is off stays silent but is shown', [(n, s) for _, n, s in hits(t)] == [(62, 9)] and 60 in t['note'])
check('the key is shown until it is let go', t['note'][int(0.15 * 48000 / BLOCK)] == 60 and t['note'][int(0.25 * 48000 / BLOCK)] == 0)
soft, _ = run(silence, midi=keys([(0.1, 48)], velocity=64), note_c=2, **DRY)
check('velocity sets the level', abs(db(rms(y)) - db(rms(soft)) - db(127 / 64)) < 0.1)
chord, _ = run(silence, midi=keys([(0.1, 48), (0.1, 52), (0.1, 55)]), **DRY)
apart = sum(run(silence, midi=keys([(0.1, n)]), **DRY)[0] for n in (48, 52, 55))
check('chords play every note', np.abs(chord - apart).max() < 1e-5 or np.abs(apart).max() > 0.8, '%.1e' % np.abs(chord - apart).max())
_, t = run(silence, midi=keys([(0.1, 60)], channel=9))
check('any MIDI channel works', len(hits(t)) == 1)
y, t = run(silence, midi=[(0.1, 0x90, 48, 127), (0.3, 0xB0, 123, 0)])
check('all notes off stops the sound', rms(y[int(0.35 * 48000):]) < 1e-6 and t['note'][-1] == 0)
_, t = run(line([52, 57], 0.6), midi=keys([(0.5, 60), (1.1, 62)]))
check('guitar and keyboard work together', [n for _, n, _ in hits(t)] == [52, 60, 57, 62], str(hits(t)))
_, t = run(np.zeros(6 * 48000), events=[(0.1, 'rec', 1), (1.9, 'rec', 0)], midi=keys([(0.35, 48)]))
check('the loop records the keyboard', [s for _, _, s in hits(t)] == [1, 1, 1] and t['play'][-1] == 1)
_, t = run(silence, midi=keys([(0.1, 60)]), lv2_enabled=0)
check('nothing plays while switched off', t['hit'].max() == 0)

# --- the face's keyboard
y, t = run(silence, events=[(0.1, 'key', 48), (0.2, 'key', 0), (0.5, 'key', 48), (0.6, 'key', 0), (1, 'key', 62), (1.1, 'key', 65), (1.2, 'key', 0)], note_f=0)
check('the face\'s keyboard plays each note as it is set', [(n, s) for _, n, s in hits(t)] == [(48, 1), (48, 1), (62, 2)], str(hits(t)))
check('and shows the key while it is down', t['note'][int(0.15 * 48000 / BLOCK)] == 48 and t['note'][int(0.25 * 48000 / BLOCK)] == 0 and 65 in t['note'])
check('tuned like any other', shifted(run(silence, events=[(0.1, 'key', 60), (0.2, 'key', 0)], note_c=2, **DRY)[0][4800 - BLOCK:, 0].astype(float), 2, 1))
_, t = run(silence, key=60)
check('a pedalboard saved with a key down loads silent', t['hit'].max() == 0)

# --- everything Fart Machine One does still works
nothing = np.zeros(5 * 48000)
presses = [(0.1 + 0.2 * i, 'fart', 1) for i in range(12)]
check('the Fart switch goes through all ten in turn', [s for _, _, s in hits(run(nothing, events=presses)[1])] == [i % 10 + 1 for i in range(12)])
check('or plays the chosen one', [s for _, _, s in hits(run(nothing, events=presses, sound=9)[1])] == [9] * 12)
_, t = run(nothing, events=[(0.1, 'pad', 4), (0.16, 'pad', 0), (0.3, 'pad', 4), (0.36, 'pad', 0)])
check('a pad press plays once, with no note', [(n, s) for _, n, s in hits(t)] == [(0, 4), (0, 4)])

# 120 BPM: a step is 125 ms, a bar 2 s. Play two notes into the loop, then stop playing.
x = np.r_[line([52, 57], 0.6), np.zeros(int(4.8 * 48000))]
_, t = run(x, events=[(0.1, 'rec', 1), (1.9, 'rec', 0)], **DRY)
h = hits(t)
check('what you play is recorded into the loop and repeats', [s for _, _, s in h[:6]] == [3, 6] * 3 and [n for _, n, _ in h[:6]] == [52, 57, 0, 0, 0, 0], str(h))
check('on the beat', all(abs(((a - 0.1) / 0.125 + 0.5) % 1 - 0.5) < 0.05 for a, n, _ in h if n == 0))
_, t = run(x, events=[(0.1, 'rec', 1), (1.5, 'play', 0), (2.5, 'play', 1)], **DRY)
check('Play off stops recording and keeps the loop', t['rec'][int(1.6 * 48000 / BLOCK)] == 0 and len(hits(t)) > 3)
_, t = run(x, events=[(0.1, 'rec', 1), (1.5, 'clear', 1), (2.5, 'play', 1)], **DRY)
check('Clear loop empties it', len(hits(t)) == 2)
_, t = run(np.zeros(48000), play=1, rec=1)
check('a pedalboard saved while recording loads stopped', t['play'][-1] == 0 and t['rec'][-1] == 0)

for sr in (44100, 48000, 96000):
    peaks = []
    for inst in (0, 1):
        x = np.clip(line(list(range(40, 70)), 0.1, sr, level=1.5), -1, 1)
        y, _ = run(x, sr, instrument=inst, sensitivity=100, reverb=100, delay=100, repeats=70, time=80, volume=18)
        peaks.append(np.abs(y).max())                       # nan if anything went wrong
    check('everything at maximum stays under full scale at %d Hz' % sr, max(peaks) < 0.981, '%.3f' % max(peaks))
y, _ = run(line([52] * 6, 0.5))
print('      default level: notes %.1f dBFS RMS in, %.1f out' % (db(rms(line([52] * 6, 0.5))), db(rms(y))))
done()
