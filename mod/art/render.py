#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Renders the plugin list's screenshot and thumbnail from the real face, mid-puff.
With an argument, also writes an animated GIF of the face there."""
import os, sys
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tests'))
from face import BUNDLE, open_face

MG = os.path.join(BUNDLE, 'modgui')
with open_face() as f:
    pedal = f.page.query_selector('.mod-pedal')
    def shot(path): pedal.screenshot(path=path, omit_background=True)
    f.change('signal', 1)
    f.change('note', 40)
    f.change('hit', 40003)
    f.wait(200)
    full = os.path.join(MG, 'screenshot-fart-tracker.png')
    shot(full)
    im = Image.open(full).convert('RGBA')
    t = im.copy(); t.thumbnail((256, 64), Image.LANCZOS)
    t.save(os.path.join(MG, 'thumbnail-fart-tracker.png'), optimize=True)
    im.quantize(128, method=Image.Quantize.FASTOCTREE, dither=0).save(full, optimize=True)
    if len(sys.argv) > 1:
        f.wait(1000)
        frames, tmp = [], sys.argv[1] + '.png'
        riff = {0: (40, 3), 6: (43, 5), 10: (45, 6), 16: (40, 3), 22: (43, 5), 26: (46, 9), 28: (45, 6)}    # tick -> note, sound
        for tick in range(32):
            if tick in riff:
                note, sound = riff[tick]
                f.change('note', note)
                f.change('hit', 1000 * note + sound + 10 * (1 + tick))
            shot(tmp)
            frames.append(Image.open(tmp).convert('RGB').quantize(96, dither=0))
            f.wait(60)
        os.remove(tmp)
        frames[0].save(sys.argv[1], save_all=True, append_images=frames[1:], duration=60, loop=0, optimize=False)
