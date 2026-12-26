// SPDX-License-Identifier: GPL-3.0-only
// Frequlence for MOD: play a guitar, bass or MIDI keyboard and every note sets off its own sound.
// NoteTracker listens, FartEngine plays. The sounds and engine come from Fart Machine One for the
// M-VAVE FM-1 by adamcharleswilsonmusic-code, itself based on FoMni and Felucca.
#include "DistrhoPlugin.hpp"

#include "FartEngine.hpp"
#include "NoteTracker.hpp"

#include <cstring>

START_NAMESPACE_DISTRHO

struct NotePort { const char* name; const char* symbol; int sound; const char* tuneName; const char* tuneSymbol; };

// The naturals take the first seven sounds, the sharps the rest: 1..10, as on the pads.
static const NotePort kNotePorts[12] = {
    { "C", "note_c", 1, "C tuning", "tune_c" },
    { "C#", "note_cs", 8, "C# tuning", "tune_cs" },
    { "D", "note_d", 2, "D tuning", "tune_d" },
    { "D#", "note_ds", 9, "D# tuning", "tune_ds" },
    { "E", "note_e", 3, "E tuning", "tune_e" },
    { "F", "note_f", 4, "F tuning", "tune_f" },
    { "F#", "note_fs", 10, "F# tuning", "tune_fs" },
    { "G", "note_g", 5, "G tuning", "tune_g" },
    { "G#", "note_gs", 8, "G# tuning", "tune_gs" },
    { "A", "note_a", 6, "A tuning", "tune_a" },
    { "A#", "note_as", 9, "A# tuning", "tune_as" },
    { "B", "note_b", 7, "B tuning", "tune_b" },
};

using fmo::kNumSounds;

static constexpr uint32_t kChunk = 64;
static constexpr int kSoundInTurn = 0;
static constexpr int kSoundRandom = kNumSounds + 1;
static constexpr uint32_t kFirstControlPort = DISTRHO_PLUGIN_NUM_INPUTS + DISTRHO_PLUGIN_NUM_OUTPUTS + 1;

class FartTrackerPlugin : public Plugin
{
public:
    FartTrackerPlugin()
        : Plugin(kParameterCount, 0, 0)
    {
        for (uint32_t i = 0; i < kParameterCount; ++i) {
            Parameter p;
            initParameter(i, p);
            fParams[i] = p.ranges.def;
        }
        fParams[kBypass] = 0.0f;
        sampleRateChanged(getSampleRate());
    }

protected:
    const char* getLabel()       const override { return "Frequlence"; }
    const char* getDescription() const override { return "Frequlence, based on Fart Machine One. Ported by HLG Audio Labs. Play a guitar or bass, one note at a time, or a MIDI keyboard, and every note sets off its own fart, lower towards C and higher towards B. Choose the sound and tuning for each note, with reverb, delay and a 16-step loop. Fart Machine One is firmware for the M-VAVE FM-1: github.com/adamcharleswilsonmusic-code/Fart-Machine-One"; }
    const char* getMaker()       const override { return DISTRHO_PLUGIN_BRAND; }
    const char* getLicense()     const override { return "http://spdx.org/licenses/GPL-3.0-only"; }
    uint32_t    getVersion()     const override { return d_version(1, 0, 6); }   // = lv2:minorVersion 2, microVersion 6
    int64_t     getUniqueId()    const override { return d_cconst('F', 'T', 'r', 'k'); }

    void initParameter(uint32_t index, Parameter& p) override
    {
        p.hints = kParameterIsAutomatable;
        if (index >= kNoteC && index <= kNoteB) {
            const NotePort& n = kNotePorts[index - kNoteC];
            soundChoice(p, n.name, n.symbol, n.sound, "Off", false);
            return;
        }
        if (index >= kTuneC && index <= kTuneB) {
            tuneChoice(p, (int)(index - kTuneC));
            return;
        }
        switch (index) {
        case kInstrument: {
            p.hints |= kParameterIsInteger;
            p.name = "Instrument"; p.symbol = "instrument";
            range(p, 0.0f, 0.0f, 1.0f);
            ParameterEnumerationValue* const v = new ParameterEnumerationValue[2];
            v[0].value = 0; v[0].label = "Guitar";
            v[1].value = 1; v[1].label = "Bass";
            p.enumValues.count = 2;
            p.enumValues.restrictedMode = true;
            p.enumValues.values = v;
            break;
        }
        case kSensitivity:
            p.name = "Sensitivity"; p.symbol = "sensitivity"; p.unit = "%";
            range(p, 50.0f, 0.0f, 100.0f);
            break;
        case kDry:
            p.name = "Dry"; p.symbol = "dry"; p.unit = "%";
            range(p, 0.0f, 0.0f, 100.0f);
            break;
        case kFart:
            trigger(p, "Fart", "fart");
            break;
        case kSound:
            soundChoice(p, "Sound", "sound", 0, "In turn", true);
            break;
        case kPlay:
            toggle(p, "Play", "play");
            break;
        case kRec:
            toggle(p, "Rec", "rec");
            break;
        case kClear:
            trigger(p, "Clear loop", "clear");
            break;
        case kTempo:
            p.name = "Tempo"; p.symbol = "tempo"; p.unit = "BPM";
            range(p, 120.0f, 40.0f, 240.0f);
            break;
        case kReverb:
            p.name = "Reverb"; p.symbol = "reverb"; p.unit = "%";
            range(p, 15.0f, 0.0f, 100.0f);
            break;
        case kDelay:
            p.name = "Delay"; p.symbol = "delay"; p.unit = "%";
            range(p, 0.0f, 0.0f, 100.0f);
            break;
        case kTime:
            p.name = "Time"; p.symbol = "time"; p.unit = "ms";
            range(p, 240.0f, 80.0f, 500.0f);
            break;
        case kRepeats:
            p.name = "Repeats"; p.symbol = "repeats"; p.unit = "%";
            range(p, 25.0f, 0.0f, 70.0f);
            break;
        case kVolume:
            p.name = "Volume"; p.symbol = "volume"; p.unit = "dB";
            range(p, 0.0f, -40.0f, 18.0f);
            break;
        case kPad:
            p.hints |= kParameterIsInteger;
            p.name = "Pad"; p.symbol = "pad";
            range(p, 0.0f, 0.0f, kNumSounds * 13);
            break;
        case kKey:
            p.hints |= kParameterIsInteger;
            p.name = "Key"; p.symbol = "key";
            range(p, 0.0f, 0.0f, 127.0f);
            break;
        case kHit:
            output(p, "Hit", "hit", 128000.0f);
            break;
        case kStep:
            output(p, "Step", "step", 16.0f);
            break;
        case kStatus:
            output(p, "Status", "status", 2.0f);
            break;
        case kNote:
            output(p, "Note", "note", 127.0f);
            break;
        case kSignal:
            output(p, "Signal", "signal", 1.0f);
            break;
        case kBypass:
            p.initDesignation(kParameterDesignationBypass);
            break;
        }
    }

    float getParameterValue(uint32_t i) const override { return i < kParameterCount ? fParams[i] : 0.0f; }

    // Called from the audio thread before run(). Triggers latch here, because the host
    // puts their port back to 0; everything else is read in run().
    void setParameterValue(uint32_t i, float v) override
    {
        if (i >= kParameterCount)
            return;
        fParams[i] = v;
        if (i == kFart && v > 0.5f)
            fFartPending = true;
        else if (i == kClear && v > 0.5f)
            fClearPending = true;
    }

    void sampleRateChanged(double sr) override
    {
        fEngine.setSampleRate((float)sr);
        fTracker.setSampleRate((float)sr);
        fDrySmooth = 1.0f - std::exp(-1.0f / (0.005f * (float)sr));
    }

    void activate() override
    {
        fEngine.reset();
        fTracker.reset();
        fHeldNote = 0;
        fFirstRun = true;
    }

    void run(const float** inputs, float** outputs, uint32_t frames,
             const MidiEvent* midi, uint32_t midiCount) override
    {
        applySettings();
        if (fFirstRun)
            startUp();
        handleControls();
        handleKey();

        // In chunks, each copied first: a host may use one buffer for input and output.
        MidiQueue queue = { midi, midi + midiCount };
        for (uint32_t at = 0; at < frames; at += kChunk) {
            const uint32_t count = frames - at < kChunk ? frames - at : kChunk;
            float input[kChunk];
            std::memcpy(input, inputs[0] + at, count * sizeof(float));
            play(input, outputs[0] + at, outputs[1] + at, at, count, queue);
        }
        while (queue.next < queue.end)              // stamped past the block, or an empty block
            handleMidi(*queue.next++);

        followTransport();
        const int from = fEngine.hitCount() == fPlayedHit ? fPlayedNote : 0;
        fParams[kHit] = fEngine.hitCount() == 0 ? 0.0f
                      : (float)(1 + fEngine.lastSound() + 10 * (int)(fEngine.hitCount() % 100) + 1000 * from);
        fParams[kStep] = fEngine.sequencer.playing() ? (float)(fEngine.sequencer.step() + 1) : 0.0f;
        fParams[kStatus] = fEngine.sequencer.recording() ? 2.0f : fEngine.sequencer.playing() ? 1.0f : 0.0f;
        fParams[kNote] = (float)(fHeldNote != 0 ? fHeldNote : fTracker.note());
        fParams[kSignal] = fTracker.open() ? 1.0f : 0.0f;
    }

private:
    struct MidiQueue { const MidiEvent* next; const MidiEvent* end; };

    static void range(Parameter& p, float def, float min, float max)
    {
        p.ranges.def = def; p.ranges.min = min; p.ranges.max = max;
    }
    // An enumeration of the ten sounds after `first`, and "Random" at the end if asked for.
    static void soundChoice(Parameter& p, const char* name, const char* symbol, int def, const char* first, bool random)
    {
        const int count = kNumSounds + (random ? 2 : 1);
        p.hints |= kParameterIsInteger;
        p.name = name; p.symbol = symbol;
        range(p, (float)def, 0.0f, (float)(count - 1));
        ParameterEnumerationValue* const v = new ParameterEnumerationValue[count];
        for (int i = 0; i < count; ++i) {
            v[i].value = (float)i;
            v[i].label = i == 0 ? first : i <= kNumSounds ? fmo_samples[i - 1].name : "Random";
        }
        p.enumValues.count = (uint8_t)count;
        p.enumValues.restrictedMode = true;
        p.enumValues.values = v;
    }
    // By default a sound is tuned to the note that plays it.
    static void tuneChoice(Parameter& p, int note)
    {
        p.hints |= kParameterIsInteger;
        p.name = kNotePorts[note].tuneName; p.symbol = kNotePorts[note].tuneSymbol;
        range(p, (float)(note + 1), 0.0f, 12.0f);
        ParameterEnumerationValue* const v = new ParameterEnumerationValue[13];
        for (int i = 0; i < 13; ++i) {
            v[i].value = (float)i;
            v[i].label = i == 0 ? "Original" : kNotePorts[i - 1].name;
        }
        p.enumValues.count = 13;
        p.enumValues.restrictedMode = true;
        p.enumValues.values = v;
    }
    static void toggle(Parameter& p, const char* name, const char* symbol)
    {
        p.hints |= kParameterIsBoolean | kParameterIsInteger;
        p.name = name; p.symbol = symbol;
        range(p, 0.0f, 0.0f, 1.0f);
    }
    static void trigger(Parameter& p, const char* name, const char* symbol)
    {
        toggle(p, name, symbol);
        p.hints |= kParameterIsTrigger;
    }
    static void output(Parameter& p, const char* name, const char* symbol, float max)
    {
        p.hints = kParameterIsOutput | kParameterIsInteger;
        p.name = name; p.symbol = symbol;
        range(p, 0.0f, 0.0f, max);
    }

    bool active() const { return fParams[kBypass] < 0.5f; }

    void applySettings()
    {
        fmo::Settings& s = fEngine.settings;
        s.reverb  = fParams[kReverb] * 0.01f;
        s.delay   = fParams[kDelay] * 0.01f;
        s.delayMs = fmo::clampf(fParams[kTime], 80.0f, 500.0f);
        s.repeats = fmo::clampf(fParams[kRepeats], 0.0f, 70.0f) * 0.01f;
        if (fParams[kVolume] != fVolumeDb) {
            fVolumeDb = fParams[kVolume];
            fVolumeGain = std::pow(10.0f, fVolumeDb * 0.05f);
        }
        s.gain = active() ? fVolumeGain : 0.0f;
        fDryTarget = active() ? fmo::clampf(fParams[kDry], 0.0f, 100.0f) * 0.01f : 1.0f;

        fTracker.setInstrument(fParams[kInstrument] > 0.5f ? fmo::NoteTracker::kBass : fmo::NoteTracker::kGuitar);
        if (fParams[kSensitivity] != fSensitivity) {
            fSensitivity = fParams[kSensitivity];
            fThresholdDb = -25.0f - 0.4f * fmo::clampf(fSensitivity, 0.0f, 100.0f);
            fTracker.setThreshold(std::pow(10.0f, fThresholdDb * 0.05f));
        }
        fEngine.sequencer.setTempo(fmo::clampf(fParams[kTempo], 40.0f, 240.0f));
    }

    // The loop starts empty, so a pedalboard saved while playing loads stopped.
    void startUp()
    {
        fFirstRun = false;
        fEngine.snapSettings();
        fDryGain = fDryTarget;
        fWasActive = active();
        fSeenPad = fParams[kPad];
        fSeenKey = fParams[kKey];
        fSeenPlay = fSeenRec = false;
        setPort(kPlay, fSeenPlay, false);
        setPort(kRec, fSeenRec, false);
        fFartPending = fClearPending = false;
    }

    void handleControls()
    {
        if (active() != fWasActive) {
            fWasActive = active();
            if (! fWasActive)
                fEngine.stop();                 // switched off: quiet, but the loop is kept
        }

        const bool play = fParams[kPlay] > 0.5f, rec = fParams[kRec] > 0.5f;
        if (play != fSeenPlay) {
            fSeenPlay = play;
            if (! play)
                fEngine.stop();
            else if (fWasActive)
                fEngine.play();
        }
        if (rec != fSeenRec) {
            fSeenRec = rec;
            if (! rec || fWasActive)
                fEngine.record(rec);
        }
        if (fClearPending)
            fEngine.clearLoop();
        if (fFartPending)
            hit(chooseSound(), 1.0f);
        fClearPending = fFartPending = false;

        if (fParams[kPad] != fSeenPad) {
            fSeenPad = fParams[kPad];
            const int pad = (int)(fSeenPad + 0.5f);
            if (pad >= 1 && pad <= kNumSounds * 13)
                hit((pad - 1) % kNumSounds, 1.0f, (pad - 1) / kNumSounds);
        }
    }

    // The face's keyboard: the port holds the note while its key is down.
    void handleKey()
    {
        if (fParams[kKey] == fSeenKey)
            return;
        fSeenKey = fParams[kKey];
        fHeldNote = (int)(fmo::clampf(fSeenKey, 0.0f, 127.0f) + 0.5f);
        if (fHeldNote > 0)
            playNote(fHeldNote, 1.0f);
    }

    // Stopping also ends recording, and recording also starts playback: move the
    // Play and Rec ports to match, so footswitch LEDs and the face tell the truth.
    void followTransport()
    {
        setPort(kPlay, fSeenPlay, fEngine.sequencer.playing());
        setPort(kRec, fSeenRec, fEngine.sequencer.recording());
    }

    void setPort(uint32_t index, bool& seen, bool value)
    {
        if ((fParams[index] > 0.5f) == value)
            return;
        // At this DPF commit the LV2 wrapper hands the index straight to the host,
        // which expects a port index, not a parameter index.
        if (canRequestParameterValueChanges()
            && requestParameterValueChange(kFirstControlPort + index, value ? 1.0f : 0.0f)) {
            fParams[index] = value ? 1.0f : 0.0f;
            seen = value;
        } else {
            seen = fParams[index] > 0.5f;       // can't move it: wait for the next press
        }
    }

    int chooseSound()
    {
        const int choice = (int)(fParams[kSound] + 0.5f);
        if (choice >= kSoundRandom) {
            fRandom = fRandom * 1664525u + 1013904223u;
            return (int)((fRandom >> 16) % (uint32_t)kNumSounds);
        }
        if (choice > kSoundInTurn)
            return choice - 1;
        const int s = fNextInTurn;
        fNextInTurn = (fNextInTurn + 1) % kNumSounds;
        return s;
    }

    void hit(int sound, float velocity, int tuning = 0)
    {
        if (fWasActive)
            fEngine.trigger(sound, velocity, tuning);
    }

    // Play one chunk, starting each sound on the exact sample: where its MIDI note arrives or
    // where a tracked note is recognised.
    void play(const float* input, float* outL, float* outR, uint32_t at, uint32_t count, MidiQueue& midi)
    {
        uint32_t done = 0;
        for (uint32_t i = 0; i < count; ++i) {
            const bool tracked = fTracker.push(input[i]);
            const bool midiDue = midi.next < midi.end && midi.next->frame <= at + i;
            if (! tracked && ! midiDue)
                continue;
            fEngine.process(outL + done, outR + done, i - done);
            done = i;
            if (tracked)
                playNote(fTracker.note(), pickStrength(fTracker.peak()));
            while (midi.next < midi.end && midi.next->frame <= at + i)
                handleMidi(*midi.next++);
        }
        fEngine.process(outL + done, outR + done, count - done);

        for (uint32_t i = 0; i < count; ++i) {
            fDryGain += fDrySmooth * (fDryTarget - fDryGain);
            outL[i] += input[i] * fDryGain;
            outR[i] += input[i] * fDryGain;
        }
        if (std::fabs(fDryTarget - fDryGain) < 1e-4f)
            fDryGain = fDryTarget;
    }

    void playNote(int note, float velocity)
    {
        const int choice = (int)(fParams[kNoteC + note % 12] + 0.5f);
        if (choice < 1 || choice > kNumSounds || ! fWasActive)
            return;
        hit(choice - 1, velocity, (int)(fParams[kTuneC + note % 12] + 0.5f));
        fPlayedNote = note;
        fPlayedHit = fEngine.hitCount();
    }

    // Any channel. Notes play what the note keys are set to; "all sound off" and "all notes off" stop.
    void handleMidi(const MidiEvent& e)
    {
        if (e.size != 3)
            return;
        const uint8_t type = e.data[0] & 0xF0, d1 = e.data[1] & 0x7F, d2 = e.data[2] & 0x7F;
        if (type == 0x90 && d2 > 0) {
            fHeldNote = d1;
            playNote(d1, (float)d2 / 127.0f);
        } else if (type == 0x80 || type == 0x90) {
            if (d1 == fHeldNote)
                fHeldNote = 0;
        } else if (type == 0xB0 && (d1 == 120 || d1 == 123)) {
            fHeldNote = 0;
            fEngine.stop();
        }
    }

    // Full strength from 27 dB above the threshold, softer below that.
    float pickStrength(float peak) const
    {
        const float db = 20.0f * std::log10(peak + 1e-9f);
        return fmo::clampf(1.0f + (db - fThresholdDb - 27.0f) / 36.0f, 0.35f, 1.0f);
    }

    fmo::FartEngine fEngine;
    fmo::NoteTracker fTracker;
    float fParams[kParameterCount];
    float fVolumeDb = 0.0f, fVolumeGain = 1.0f, fSeenPad = 0.0f, fSeenKey = 0.0f;
    float fSensitivity = -1.0f, fThresholdDb = -45.0f;
    float fDryTarget = 0.0f, fDryGain = 0.0f, fDrySmooth = 0.01f;
    bool fFirstRun = true, fWasActive = true;
    bool fSeenPlay = false, fSeenRec = false;
    bool fFartPending = false, fClearPending = false;
    int fNextInTurn = 0, fPlayedNote = 0;      // the note behind hit number fPlayedHit
    int fHeldNote = 0;                              // the last MIDI or face key still down, 0 = none
    uint32_t fPlayedHit = 0;
    uint32_t fRandom = 0x1F0F0Fu;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FartTrackerPlugin)
};

Plugin* createPlugin() { return new FartTrackerPlugin(); }

END_NAMESPACE_DISTRHO
