// SPDX-License-Identifier: GPL-3.0-only
#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND       "HLG Audio Labs"
#define DISTRHO_PLUGIN_NAME        "Frequlence"
// The first builds were called Fart Tracker. The URI keeps that name: saved pedalboards refer to it.
#define DISTRHO_PLUGIN_URI         "urn:mod-cookbook:fart-tracker"
#define DISTRHO_PLUGIN_LV2_CATEGORY "lv2:InstrumentPlugin"

#define DISTRHO_PLUGIN_HAS_UI       0
#define DISTRHO_PLUGIN_IS_RT_SAFE   1
#define DISTRHO_PLUGIN_IS_SYNTH     0
#define DISTRHO_PLUGIN_NUM_INPUTS   1
#define DISTRHO_PLUGIN_NUM_OUTPUTS  2
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT 1
// PLAY and REC move each other, as on the FM-1; the host then updates knobs, LEDs and face.
#define DISTRHO_PLUGIN_WANT_PARAMETER_VALUE_CHANGE_REQUEST 1

// Control ports in TTL order (they follow the audio input, the two outputs and the MIDI input).
enum Parameters {
    kInstrument = 0, // 0 guitar, 1 bass
    kSensitivity,
    kDry,            // how much of the instrument itself is heard
    kNoteC,          // twelve ports, C to B: 0 off, 1..10 the sound this note plays
    kNoteB = kNoteC + 11,
    kTuneC,          // twelve ports, C to B: 0 as recorded, 1..12 tunes that note's sound to C..B
    kTuneB = kTuneC + 11,
    kFart,           // trigger: play the sound chosen by kSound
    kSound,          // 0 in turn, 1..10 one sound, 11 random
    kPlay,
    kRec,
    kClear,          // trigger: erase the loop
    kTempo,
    kReverb,
    kDelay,
    kTime,
    kRepeats,
    kVolume,
    kPad,            // 0 none, 1..10 plays that sound (the face's pads), + 10 * tuning
    kKey,            // 0 none, else the MIDI note of the face's keyboard being pressed
    kHit,            // output: 0 none yet, else 1 + sound + 10 * (hit count mod 100) + 1000 * note played
    kStep,           // output: 0 stopped, 1..16
    kStatus,         // output: 0 stop, 1 play, 2 rec
    kNote,           // output: MIDI number of the note held on the keyboard or being played, 0 none
    kSignal,         // output: 1 while the input is loud enough to track
    kBypass,
    kParameterCount
};

#endif
