#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What the pads, keys, buttons and plugin values do on the face.
tools/face_click_test.py covers the knobs."""
import os, re, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools'))
from face import open_face
from lv2test import check, done

NAMES = ['TOOT', 'TRUMP', 'PFFT', 'RASPBERRY', 'WIND', 'FLATULENCE', 'BOTTOM BURP', 'AIR BISCUIT', 'RIPPER', 'SBD']

JS = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                       '../bundle/fart-tracker.lv2/modgui/script-fart-tracker.js')).read()
glyphs = re.search(r'FONT_CHARS = "(.*?)"', JS).group(1)
shown = ''.join(re.findall(r"centred\([^;]*?'([^']*)', PAPER\)", JS))
check("the screen's font has every letter of the title", shown and set(shown) <= set(glyphs), shown)

with open_face() as f:
    pg = f.page
    puffs = lambda: pg.evaluate('DATA.puffs.filter(p => p !== null).length')
    lit = lambda sel: pg.evaluate('s => document.querySelector(s).classList.contains("lit")', sel)
    def at(sel):
        b = pg.query_selector(sel).bounding_box()
        return b['x'] + b['width'] / 2, b['y'] + b['height'] / 2
    def press(sel): pg.mouse.move(*at(sel)); pg.mouse.down()

    for i in range(1, 11):
        press('.fmo-pad-%d' % i); drawn = puffs(); pg.mouse.up(); f.wait(60)
        sent = f.sets()
        if sent != [['pad', i], ['pad', 0]] or drawn < 1 or pg.evaluate('DATA.caption') != NAMES[i - 1]:
            check('pad %d' % i, False, str((sent, drawn))); break
    else:
        check('each pad plays its sound, returns to 0 and puffs at once', True)
    check('puffs never exceed four', puffs() == 4, str(puffs()))

    f.wait(3000)
    f.change('hit', 1); f.wait(1000)
    press('.fmo-pad-3'); pg.mouse.up(); f.wait(20)
    f.change('hit', 1 + 2 + 10); f.wait(20)
    check("a pad's echo from the plugin draws no second puff", puffs() == 1, str(puffs()))
    f.wait(2000)
    f.change('hit', 1 + 4 + 10 * 4)
    check('three hits in one update draw three puffs', puffs() == 3, str(puffs()))
    f.wait(520)
    check('the animation ends and its timer stops', puffs() == 0 and pg.evaluate('DATA.timer') is None)
    f.sets()

    press('[fmo-button="play"]'); pg.mouse.up()
    check('PLAY turns play on', f.sets() == [['play', 1]])
    f.change('status', 1); f.change('step', 1)
    check('its lamp follows the plugin', lit('[fmo-button="play"]') and not lit('[fmo-button="rec"]'))
    press('[fmo-button="rec"]'); f.wait(100); pg.mouse.up()
    check('tapping REC turns rec on', f.sets() == [['rec', 1]])
    f.change('status', 2)
    check('REC lamp lights', lit('[fmo-button="rec"]'))
    press('[fmo-button="rec"]'); f.wait(1100)
    held = f.sets(); pg.mouse.up(); f.wait(10)
    check('holding REC for a second clears the loop and nothing else', held[:1] == [['clear', 1]] and ['rec', 0] not in f.sets(), str(held))
    f.change('rec', 0); f.change('play', 0); f.change('status', 0); f.change('step', 0)
    press('[fmo-button="play"]'); pg.mouse.up()
    check('PLAY works again after the plugin has moved the ports', f.sets() == [['play', 1]])
    f.change('rec', 0); f.change('play', 0); f.change('status', 0); f.wait(3000); f.sets()

    # --- tracked notes
    caption = lambda: pg.evaluate('DATA.message ? DATA.message.join("/") : DATA.caption')
    has = lambda sel, c: pg.evaluate('([s, c]) => document.querySelector(s).classList.contains(c)', [sel, c])
    label = lambda n: pg.evaluate('n => document.querySelector("[fmo-key=\\"" + n + "\\"] .fmo-label").style.backgroundPosition', n)
    def tap(sel): press(sel); pg.mouse.up(); f.wait(5)
    f.change('note', 40); f.change('hit', 40000 + 1 + 2 + 10 * 5); f.wait(20)
    check('a tracked note shows its name, sound, key and pad', caption() == 'E2 PFFT' and lit('[fmo-key="4"]') and lit('.fmo-pad-3') and puffs() == 1, caption())
    f.wait(400)
    check('its key stays lit while the note sounds', lit('[fmo-key="4"]') and not lit('.fmo-pad-3'))
    f.change('note', 0)
    check('and goes out with it', not lit('[fmo-key="4"]'))
    f.change('note', 61); f.change('hit', 61000 + 1 + 7 + 10 * 6); f.wait(400)
    check('a held MIDI key does the same', caption() == 'C#4 AIR BISCUIT' and lit('[fmo-key="1"]'), caption())
    f.change('note', 0)
    f.change('hit', 1 + 4 + 10 * 7); f.wait(20)
    check('a hit from the loop shows no note', caption() == 'WIND' and not lit('[fmo-key="4"]'), caption())
    f.change('signal', 1)
    check('the input lamp follows the signal', lit('.fmo-signal'))

    # --- giving a note its sound and tuning
    tuning = lambda n: pg.evaluate('n => document.querySelector("[fmo-key=\\"" + n + "\\"] .fmo-tuning").style.backgroundPosition', n)
    check('every note starts tuned to itself', [tuning(n) for n in range(12)] == ['%dpx 0px' % (-44 * (n + 1)) for n in range(12)])
    tap('[fmo-key="0"]')
    check('tapping a note marks it, its sound and its tuning', has('[fmo-key="0"]', 'chosen') and has('.fmo-pad-1', 'chosen')
          and has('[fmo-tune="1"]', 'chosen') and f.sets() == [] and caption() == 'NOTE C PLAYS/TOOT IN C', caption())
    f.change('note', 45); f.change('hit', 45000 + 1 + 5 + 10 * 8); f.wait(1600)
    check('playing meanwhile keeps the choice open', caption() == 'NOTE C PLAYS/TOOT IN C', caption())
    f.change('note', 0)
    tap('.fmo-pad-2'); f.wait(80)
    sent = f.sets()
    check('TRUMP for C plays TRUMP tuned to C', sent == [['note_c', 2], ['pad', 12], ['pad', 0]] and caption() == 'NOTE C PLAYS/TRUMP IN C', str(sent))
    tap('[fmo-tune="8"]'); f.wait(80)
    sent = f.sets()
    check('another tuning can be chosen, and is heard', sent == [['tune_c', 8], ['pad', 82], ['pad', 0]] and tuning(0) == '-352px 0px'
          and has('[fmo-tune="8"]', 'chosen') and not has('[fmo-tune="1"]', 'chosen'), str(sent))
    tap('[fmo-tune="0"]'); f.wait(80)
    sent = f.sets()
    check('and ORIGINAL', sent == [['tune_c', 0], ['pad', 2], ['pad', 0]] and tuning(0) == '0px 0px' and caption() == 'NOTE C PLAYS/TRUMP ORIGINAL', str(sent))
    tap('.fmo-pad-0'); f.wait(80)
    check('OFF switches the note off, silently', f.sets() == [['note_c', 0]] and label(0) == '0px 0px' and caption() == 'NOTE C PLAYS/NOTHING', caption())
    tap('[fmo-key="2"]')
    check('tapping another note moves to it', not has('[fmo-key="0"]', 'chosen') and has('[fmo-key="2"]', 'chosen') and has('[fmo-tune="3"]', 'chosen'))
    tap('[fmo-key="2"]'); f.wait(10)
    check('tapping it again lets go', pg.evaluate('document.querySelectorAll(".chosen").length') == 0 and f.sets() == [])
    tap('.fmo-pad-2'); f.wait(80)
    check('after that the sounds only play, as recorded', f.sets() == [['pad', 2], ['pad', 0]])
    tap('[fmo-tune="5"]'); tap('.fmo-pad-0'); f.wait(80)
    check('and the tunings and OFF do nothing', f.sets() == [])
    f.wait(1500); f.change('note', 48)
    check('a note that is off still shows', caption() == 'C3 OFF' and lit('[fmo-key="0"]'), caption())
    f.change('note', 0)
    f.change('note_b', 1); f.change('tune_b', 0)
    check('changes made elsewhere show on the key', label(11) == '-44px 0px' and tuning(11) == '0px 0px', label(11))
    # --- the keyboard
    f.change('note_b', 7); f.change('tune_b', 12); f.wait(1000)
    piano = lambda n: '[fmo-note="%d"]' % n
    press(piano(50)); f.wait(100)
    check('pressing a key plays its note and lights it', f.sets() == [['key', 50]] and lit(piano(50)) and lit('[fmo-key="2"]') and caption() == 'D3 TRUMP', caption())
    before = puffs(); f.change('note', 50); f.change('hit', 50000 + 1 + 1 + 10 * 9); f.wait(5)
    check("the plugin's echo draws no second puff", puffs() == before == 1, str((before, puffs())))
    pg.mouse.up(); f.wait(5); f.change('note', 0)
    check('letting go releases it', f.sets() == [['key', 0]] and not lit(piano(50)))
    press(piano(61)); pg.mouse.up(); early = f.sets(); f.wait(80)
    check('a quick tap is held for long enough', early == [['key', 61]] and f.sets() == [['key', 0]], str(early))
    press(piano(64)); pg.mouse.move(*at(piano(65))); pg.mouse.move(*at(piano(67))); pg.mouse.up(); f.wait(80)
    check('dragging slides along the keys', f.sets() == [['key', 64], ['key', 65], ['key', 67], ['key', 0]])
    tap(piano(48)); f.wait(80)
    check('a note that is off makes no puff', f.sets() == [['key', 48], ['key', 0]] and caption() == 'C3 OFF', caption())
    f.change('note', 28); up = lit(piano(52)); f.change('note', 0)
    check('notes beyond the keyboard light the same key an octave in', up and not lit(piano(52)))
    f.wait(2000); f.sets()

    tap('[fmo-button="instrument"]')
    check('the instrument switch goes to bass', f.sets() == [['instrument', 1]] and has('[fmo-button="instrument"]', 'bass'))
    tap('[fmo-button="instrument"]')
    check('and back', f.sets() == [['instrument', 0]] and not has('[fmo-button="instrument"]', 'bass'))
done()
