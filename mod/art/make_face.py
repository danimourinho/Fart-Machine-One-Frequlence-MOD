#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Draws the pedal face's own art: background.png, knob.png and the note keys' labels (all at 2x).

    python3 art/make_face.py <folder with BarlowSemiCondensed-Bold.ttf>

Colours come from the firmware's cartoon.h. Positions here and in the stylesheet
are in face pixels and have to agree.
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageOps

OUT = os.path.join(os.path.dirname(__file__), '../bundle/fart-tracker.lv2/modgui')
FONT = os.path.join(sys.argv[1], 'BarlowSemiCondensed-Bold.ttf')
W, H, TOP = 740, 708, 54                   # TOP: the title band above everything else
SS, OUT_SCALE = 6, 2                       # drawn at 6x, saved at 2x
PAPER, INK, SHIRT, SHIRT_HI = (251, 244, 222), (37, 48, 62), (103, 183, 145), (123, 201, 160)
SKIN, CHEEK, SHADOW = (247, 177, 120), (234, 137, 105), (78, 146, 116)
SHARP, LOGO = (76, 91, 100), (35, 31, 32)

KNOBS = [(name, 350 + 102 * (i % 4), TOP + 76 + 108 * (i // 4)) for i, name in enumerate(
    ('SENSITIVITY', 'DRY', 'REVERB', 'DELAY', 'TIME', 'REPEATS', 'TEMPO', 'VOLUME'))]
NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
KEY_X, KEY_Y, KEY_W, KEY_H, KEY_STEP = 24, TOP + 302, 46, 80, 51
PADS = ['TOOT', 'TRUMP', 'PFFT', 'RASP\nBERRY', 'WIND', 'FLATU\nLENCE', 'BOTTOM\nBURP', 'AIR\nBISCUIT', 'RIPPER', 'SBD']
PAD_X, PAD_Y, PAD_W, PAD_H, PAD_STEP = 24, TOP + 406, 52, 56, 55.5
TUNE_Y, TUNE_H = TOP + 484, 34
FRAMES, KNOB, SWEEP = 65, 64, 270


def save(im, name, size, colours):
    im = im.resize(size, Image.LANCZOS)
    alpha = im.getchannel('A') if im.mode == 'RGBA' else None
    q = im.quantize(colours, method=Image.Quantize.FASTOCTREE if alpha else Image.Quantize.MEDIANCUT, dither=0)
    q.save(os.path.join(OUT, name), optimize=True)


class Canvas:
    """ImageDraw in face pixels."""
    def __init__(self, w, h):
        self.im = Image.new('RGBA', (w * SS, h * SS), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)

    def box(self, x, y, w, h, r, fill, line=0):
        self.d.rounded_rectangle([x * SS, y * SS, (x + w) * SS - 1, (y + h) * SS - 1], r * SS, fill, INK, line * SS)

    def disc(self, x, y, r, fill, line=0):
        self.d.ellipse([(x - r) * SS, (y - r) * SS, (x + r) * SS, (y + r) * SS], fill, INK, line * SS)

    def text(self, x, y, s, size, fill, anchor='mm'):
        f = ImageFont.truetype(FONT, size * SS)
        self.d.multiline_text((x * SS, y * SS), s, fill, f, anchor, align='center', spacing=0)


def title(c):
    c.text(27, 48, 'Frequlence', 40, INK, 'ls')
    c.text(28, 64, 'based on Fart Machine One', 14, INK, 'ls')
    logo = Image.open(os.path.join(os.path.dirname(__file__), 'hlg-logo.png'))        # dark on white
    h = 44 * SS
    logo = ImageOps.invert(logo).resize((logo.width * h // logo.height, h), Image.LANCZOS)
    c.im.paste(Image.new('RGBA', logo.size, LOGO), (712 * SS - logo.width, 19 * SS), logo)
    c.text(668, 46, 'ported by HLG Audio Labs', 16, INK, 'rs')


def background():
    c = Canvas(W, H)
    c.box(0, 0, W, H, 26, SHADOW, 4)
    c.box(0, 0, W, H - 6, 26, SHIRT, 4)
    c.box(12, 12, W - 24, H - 30, 18, SHIRT_HI)
    c.box(16, TOP + 16, 264, 264, 14, INK)                 # screen bezel: canvas at 28, TOP + 28
    title(c)
    for name, x, y in KNOBS:
        for i in range(11):                                # scale dots over the knob's sweep
            a = math.radians(135 + SWEEP * i / 10)
            c.disc(x + 39 * math.cos(a), y + 39 * math.sin(a), 1.6, INK)
        c.text(x, y + 47, name, 15, INK)
    for i, name in enumerate(PADS + ['OFF']):
        x = int(PAD_X + i * PAD_STEP)
        c.box(x, PAD_Y, PAD_W, PAD_H, 10, INK)
        c.box(x + 3, PAD_Y + 3, PAD_W - 6, PAD_H - 10, 7, PAPER)
        c.text(x + PAD_W / 2, PAD_Y + 25, name, 12, INK)
    for i, name in enumerate(NOTES):
        x, sharp = KEY_X + i * KEY_STEP, '#' in name
        c.box(x, KEY_Y, KEY_W, KEY_H, 9, INK)
        c.box(x + 3, KEY_Y + 3, KEY_W - 6, KEY_H - 10, 6, SHARP if sharp else PAPER)
        c.text(x + KEY_W / 2, KEY_Y + 16, name, 17, PAPER if sharp else INK)
    c.text(328, TOP + 394, 'TAP A NOTE, THEN ITS SOUND...', 11, INK)
    c.text(328, TOP + 473, '...AND WHAT TO TUNE IT TO', 11, INK)
    for i, name in enumerate(['ORIGINAL'] + NOTES):
        x, w = (24, 80) if i == 0 else (65 + 44 * i, 40)
        c.box(x, TUNE_Y, w, TUNE_H, 9, INK)
        c.box(x + 3, TUNE_Y + 3, w - 6, TUNE_H - 9, 6, SHARP if '#' in name else PAPER)
        c.text(x + w / 2, TUNE_Y + 15, name, 14, PAPER if '#' in name else INK)
    c.text(300, TOP + 58, 'IN', 11, INK)
    c.box(326, TOP + 254, 108, 36, 10, INK)                      # guitar or bass
    c.box(329, TOP + 257, 102, 26, 7, PAPER)
    c.text(357, TOP + 270, 'GUITAR', 13, INK)
    c.text(406, TOP + 270, 'BASS', 13, INK)
    for x, name in ((446, 'PLAY'), (566, 'REC')):          # buttons with a lamp at the left
        c.box(x, TOP + 254, 108, 36, 10, INK)
        c.box(x + 3, TOP + 257, 102, 26, 7, PAPER)
        c.text(x + 62, TOP + 270, name, 15, INK)
    c.disc(684, TOP + 428, 27, INK)                              # footswitch
    c.disc(684, TOP + 426, 23, (199, 205, 205))
    c.disc(684, TOP + 426, 16, (226, 230, 228))
    c.box(21, 579, 46 * 15 + 6, 102, 10, INK)              # keyboard, C3 to C5; the stylesheet draws the dark keys
    for i in range(15):
        c.box(24 + 46 * i + 1, 582, 44, 94, 7, PAPER)
        c.text(24 + 46 * i + 23, 662, 'CDEFGAB'[i % 7] + (str(3 + i // 7) if i % 7 == 0 else ''), 13, INK)
    save(c.im, 'background.png', (W * OUT_SCALE, H * OUT_SCALE), 64)


def knob():
    strip = Image.new('RGBA', (KNOB * SS * FRAMES, KNOB * SS), (0, 0, 0, 0))
    for i in range(FRAMES):
        c = Canvas(KNOB, KNOB)
        a = math.radians(135 + SWEEP * i / (FRAMES - 1))
        m = KNOB / 2
        c.disc(m, m + 2, 29, INK)
        c.disc(m, m, 29, SKIN, 3)
        c.disc(m, m, 20, CHEEK)
        c.disc(m, m - 1, 19, SKIN)
        px, py = math.cos(a), math.sin(a)
        c.d.line([(m + 10 * px) * SS, (m + 10 * py) * SS, (m + 24 * px) * SS, (m + 24 * py) * SS], INK, 5 * SS)
        for r in (10, 24):
            c.disc(m + r * px, m + r * py, 2.5, INK)
        strip.paste(c.im, (i * KNOB * SS, 0))
    save(strip, 'knob.png', (KNOB * OUT_SCALE * FRAMES, KNOB * OUT_SCALE), 32)



def strip(name, words, h, colour, plate=None):
    """What a note key shows: one frame for each value of a port."""
    w = 44
    c = Canvas(w * len(words), h)
    for i, word in enumerate(words):
        if plate:
            c.box(w * i + 4, 0, w - 8, h, 5, plate)
        c.text(w * (i + 0.5), h / 2, word, 11 if '\n' in word else 12, colour)
    save(c.im, name, (w * OUT_SCALE * len(words), h * OUT_SCALE), 16)


background()
knob()
strip('labels.png', ['OFF'] + PADS, 26, INK)
strip('labels-sharp.png', ['OFF'] + PADS, 26, PAPER)
strip('tunings.png', ['ORIG.'] + NOTES, 16, INK, SKIN)
