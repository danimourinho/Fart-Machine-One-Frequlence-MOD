# Frequlence for MOD

Based on [Fart Machine One](https://github.com/adamcharleswilsonmusic-code/Fart-Machine-One) by adamcharleswilsonmusic-code. Ported by HLG Audio Labs. This is a modified version, not the original.

![Frequlence on MOD](images/frequlence.gif)

Play a guitar or bass, one note at a time, or a MIDI keyboard, and every note sets off its own fart, lower towards C and higher towards B. You choose which.
For the MOD Dwarf, Duo X and Duo. It installs next to Fart Machine One, whose ten recordings, effects,
loop and animated screen it uses.

## Install

1. Connect the MOD over USB and open https://builder.mod.audio/buildroot in Chrome.
2. Upload [`frequlence.mk`](frequlence.mk) (keep the filename: the builder matches it against the recipe's contents),
   wait for the build, press **Install**. The plugin was first called Fart Tracker; its bundle and internal ID
   keep that name, so saved pedalboards still work and an install replaces the older versions.
3. Put **Frequlence** first in the pedalboard, before any drive, chorus or reverb. Instrument in, two outputs out.
   For a keyboard or pads, connect their MIDI input to the plugin's MIDI jack. No instrument is needed then.

## Setting up

- Switch **GUITAR / BASS** to what you are playing. Bass reaches down to a five-string's low B and takes a little longer.
- **IN** lights when you are loud enough to track. If it stays dark, raise **Sensitivity**; if it lights on its own, lower it.
- To change what a note plays, tap it in the top row. Then tap a sound (or OFF) and a tuning: ORIGINAL or any of the
  twelve notes. You hear each choice. Tap the note again when you are done.
- Every note starts tuned to itself. The choices are saved with the pedalboard.
- The keyboard at the bottom plays the notes as they are set, with the mouse or by touch; drag the mouse to slide along it.
  It also shows what you play on your instrument.

## Controls

| Control | What it does |
| --- | --- |
| Instrument | Guitar or Bass |
| Sensitivity | How quiet a note can be: from -25 dBFS at 0 to -65 dBFS at 100 |
| Dry | How much of your instrument is heard. 0 = only the farts |
| C to B | The sound each note plays, in every octave, or Off |
| C tuning to B tuning | What that sound is tuned to, or Original for the recording as it is |
| Fart, Sound | For a footswitch: plays a sound in turn, a chosen one, or a random one |
| Play, Rec, Clear loop, Tempo | One bar of sixteenths; Rec captures what you play. Hold the face's REC for a second to clear it |
| Reverb, Delay, Time, Repeats, Volume | As on Fart Machine One |
| Key | The key of the face's keyboard being pressed; the face uses it |
| Pad | The pad being pressed, plus 10 times its tuning; the face uses it |

Switched off, the instrument passes through unchanged.

## MIDI

Every MIDI note, on any channel, plays what its note key is set to, sound and tuning, in every octave. Velocity sets the
level, chords work, and there is no tracking delay. It plays alongside the guitar or bass, and Rec captures both.
"All notes off" and "all sound off" stop everything. To move a knob or switch with a controller, use MOD's own MIDI learn.

## Tuning

A tuned sound is the recording itself, played slower or faster like tape, so it keeps its character. F#, the middle
of the scale, leaves it untouched; C is six semitones lower and longer, B five higher and shorter. The steps are exact
semitones, but the recordings have no steady pitch of their own, so a tuned sound follows the melody rather than
matching a tuner. It is the same in every octave. The loop remembers the tuning of what it records.

## How well it tracks

`tests/test_recordings.py`, with recordings of real instruments, one note after another at 2.5 and 6.7 notes a second:

| | Right note | Heard after (median) | 90% within |
| --- | --- | --- | --- |
| Electric guitar | 100% | 25 ms | 33 ms |
| Electric bass | 98 to 100% | 45 to 47 ms | 67 ms |
| Acoustic guitar | 90 to 92% | 36 to 44 ms | 63 ms |
| Notes overlapping by 60 ms | 86 to 92% | 31 to 67 ms | 95 ms |

It follows one note at a time: chords usually play nothing, and strings left ringing into each other cause
missed or extra notes. The wait is the note itself: a low E has to swing twice before its pitch can be told.

## Layout and tests

Run everything from this folder (`mod/`); `..` is the original project around it. `check.sh` writes the recipe to
`dist/`; `frequlence.mk` here is a copy of it.

`plugins/` holds the sound code (`NoteTracker.hpp` listens, `FartEngine.hpp` plays), `bundle/` the LV2 files and
the face, `art/` the scripts that draw the face, `tools/` the MOD plugin playbook's tools (`lv2host.c`,
`ttlcmp.py`, `check.sh` and `assemble_recipe.py` changed).

```sh
PB_HEADER=docs/recipe-header.txt tools/check.sh --name frequlence --src plugins/fart-tracker --bundle bundle/fart-tracker.lv2 --test tests/test_fart_tracker.py
python3 tests/test_recordings.py <tonejs-instruments>/samples     # needs PB_SO and PB_HOST, see tools/lv2test.py
sh tests/parity.sh ..                                              # engine against the firmware's
python3 tests/test_face.py
python3 tools/face_click_test.py bundle/fart-tracker.lv2
```

Raise `getVersion()` and `lv2:microVersion` together for every upload, or MOD shows the old version.

## Changes

- 1.0.6: the name is now spelled Frequlence. The recipe is now `frequlence.mk`; the plugin itself did not change with it.
- 1.0.5: a keyboard on the face.
- 1.0.4: renamed FREQULENCE, with credits and the HLG logo on the face.
- 1.0.3: MIDI input.
- 1.0.2: tuning shifts the real recording instead of rebuilding it, which made all sounds alike.
- 1.0.1: each note's sound can be tuned to any note, or left as recorded. OFF has its own pad.
- 1.0.0: first version.

## Licence

GPL-3.0-only, like Fart Machine One (`LICENSE`). The HLG logo belongs to HLG Audio Labs. The recordings are CC0 (`docs/SAMPLES-ATTRIBUTION.md`).
Other credits: `bundle/fart-tracker.lv2/LICENSES.txt`. The playbook's tools are MIT.
