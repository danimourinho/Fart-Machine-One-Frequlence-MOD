# Frequlence: source and tests

How to install and play it: [the main README](../README.md). The file for MOD's builder: [`frequlence.mk`](frequlence.mk).

Run everything from this folder. `check.sh` writes the recipe to `dist/`; `frequlence.mk` here is a copy of it.

`plugins/` holds the sound code (`NoteTracker.hpp` listens, `FartEngine.hpp` plays), `bundle/` the LV2 files and
the face, `art/` the scripts and font that draw the face, `tools/` the MOD plugin playbook's tools (`lv2host.c`,
`ttlcmp.py`, `check.sh` and `assemble_recipe.py` changed).

```sh
PB_HEADER=docs/recipe-header.txt tools/check.sh --name frequlence --src plugins/fart-tracker --bundle bundle/fart-tracker.lv2 --test tests/test_fart_tracker.py
python3 tests/test_recordings.py <tonejs-instruments>/samples     # needs PB_SO and PB_HOST, see tools/lv2test.py
sh tests/parity.sh <checkout of the original firmware>            # engine against the firmware's
python3 art/make_face.py art/fonts                                # redraws the face's artwork
python3 tests/test_face.py
python3 tools/face_click_test.py bundle/fart-tracker.lv2
```

Raise `getVersion()` and `lv2:microVersion` together for every upload, or MOD shows the old version.

The parity test needs the [original firmware](https://github.com/adamcharleswilsonmusic-code/Fart-Machine-One) at commit 5e49a21, which the port was made from.

Licence: GPL-3.0-only, see [`LICENSE.txt`](../LICENSE.txt).
