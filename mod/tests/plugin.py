# SPDX-License-Identifier: GPL-3.0-only
"""Runs the built plugin through tools/lv2host and reads back what it played."""
import os, subprocess, sys, tempfile
import numpy as np
sys.path.insert(0, os.environ.get('PB_TOOLS', os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools')))

NOTES = ['note_c', 'note_cs', 'note_d', 'note_ds', 'note_e', 'note_f', 'note_fs', 'note_g', 'note_gs', 'note_a', 'note_as', 'note_b']
SOUNDS = [1, 8, 2, 9, 3, 4, 10, 5, 8, 6, 9, 7]              # the default sound of each note, C to B
TUNES = [n.replace('note', 'tune') for n in NOTES]          # each tuned to its own note by default: 1..12, 0 = as recorded
NAMES = ['instrument', 'sensitivity', 'dry'] + NOTES + TUNES + ['fart', 'sound', 'play', 'rec', 'clear', 'tempo', 'reverb', 'delay',
         'time', 'repeats', 'volume', 'pad', 'key', 'hit', 'step', 'status', 'note', 'signal', 'lv2_enabled']
DEFAULTS = dict(list(zip(NOTES, SOUNDS)) + [(t, i + 1) for i, t in enumerate(TUNES)], instrument=0, sensitivity=50, dry=0, fart=0, sound=0, play=0, rec=0, clear=0, tempo=120,
                reverb=15, delay=0, time=240, repeats=25, volume=0, pad=0, key=0, hit=0, step=0, status=0, note=0, signal=0, lv2_enabled=1)
FIRST = 4                                                   # the audio input, two outputs and the MIDI input come first
BLOCK = 128


def run(x, sr=48000, events=(), midi=(), requests=True, **controls):
    """x: the instrument. events: (second, control, value). midi: (second, status, data 1, data 2). Returns the stereo output and a dict
    of every control's value after each block."""
    c = dict(DEFAULTS, **controls)
    with tempfile.TemporaryDirectory() as d:
        path = lambda n: os.path.join(d, n)
        np.asarray(x, np.float32).tofile(path('in'))
        np.array([(int(t * sr + 0.5), a, b, c) for t, a, b, c in midi], np.int32).reshape(-1, 4).tofile(path('midi'))
        env = dict(os.environ, PB_ATOM_IN='1', PB_MIDI_IN=path('midi'), PB_BLOCK=str(BLOCK), PB_TRACE_ALL=path('trace'),
                   PB_TRIGGERS='%d,%d' % (FIRST + NAMES.index('fart'), FIRST + NAMES.index('clear')))
        if not requests:
            env['PB_NO_REQUEST'] = '1'
        subprocess.run(os.environ['PB_HOST'].split() + [os.environ['PB_SO'], path('in'), path('out'), str(sr), '1', '2']
                       + ['%g' % c[n] for n in NAMES]
                       + ['@%d:%d=%g' % (t * sr, FIRST + NAMES.index(n), v) for t, n, v in events],
                       env=env, check=True, stdout=subprocess.DEVNULL)
        trace = np.fromfile(path('trace'), np.float32).reshape(-1, len(NAMES))
        return np.fromfile(path('out'), np.float32).reshape(-1, 2), {n: trace[:, i] for i, n in enumerate(NAMES)}


def hits(trace, sr=48000):
    """(second, tracked MIDI note or 0, sound 1..10) of every hit the plugin reported."""
    h = trace['hit'].astype(int)
    return [(round(float(i * BLOCK / sr), 3), int(h[i]) // 1000, (int(h[i]) - 1) % 10 + 1) for i in np.nonzero(np.diff(h, prepend=0))[0]]
