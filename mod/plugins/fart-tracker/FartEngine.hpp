// SPDX-License-Identifier: GPL-3.0-only
// Fart Machine One's sound engine: ten one-shot samples, eight voices, a 16-step loop,
// an echo and a plate reverb. Ported from firmware/src/dsp/omni.c; at 44.1 kHz it
// matches the firmware sample for sample (tests/parity.cpp). Tuning a sound is new.
#pragma once

#include "DspUtil.hpp"
#include "Plate.hpp"
#include "SampleBank.h"
#include "Sequencer.hpp"

#include <vector>

namespace fmo {

static constexpr int kNumSounds = (int)(sizeof(fmo_samples) / sizeof(fmo_samples[0]));

struct Settings {
    float reverb = 0.15f;       // 0..1
    float delay = 0.0f;         // 0..1
    float delayMs = 240.0f;     // 80..500
    float repeats = 0.25f;      // 0..0.7
    float gain = 1.0f;          // linear
};

class FartEngine
{
public:
    Settings settings;
    Sequencer<kNumSounds> sequencer;

    // Allocates. Not for the audio thread.
    void setSampleRate(float sr)
    {
        fSampleRate = sr;
        fSampleStep = kBankRate / sr;
        fEcho.assign((size_t)(kMaxDelayMs * 0.001f * sr) + 4, 0.0f);
        fPlate.setSampleRate(sr);
        sequencer.setSampleRate(sr);
        fSmooth = rateCoef(0.002f, sr);
        fTimeSmooth = rateCoef(0.0002f, sr);
        fDeclick = 1.0f - rateCoef(0.01f, sr);
        reset();
    }

    // Back to power-on: silence, empty loop, smoothers on their targets.
    void reset()
    {
        sequencer.stop();
        sequencer.erase();
        clearSound();
        fResidueL = fResidueR = fLastL = fLastR = 0.0f;
        snapSettings();
    }

    void snapSettings()
    {
        fNow = settings;
        fNow.delayMs = settings.delayMs * (fSampleRate / 1000.0f);
    }

    // tuning: 0 = as recorded, 1..12 = C..B, see speedOf().
    void trigger(int sound, float velocity, int tuning = 0)
    {
        startVoice(sound, velocity, tuning);
        if (sequencer.recording())
            sequencer.record(sound, velocity, tuning);
    }

    void play() { if (! sequencer.playing()) sequencer.start(); }
    void stop() { sequencer.stop(); silence(); }
    void clearLoop() { stop(); sequencer.erase(); }

    void record(bool on)
    {
        sequencer.setRecording(on);
        if (on)
            play();
    }

    // Every start of a sound, live or from the loop: for the animation.
    int  lastSound() const { return fLastSound; }
    uint32_t hitCount() const { return fHits; }

    void process(float* outL, float* outR, uint32_t frames)
    {
        const float delayTarget = settings.delayMs * (fSampleRate / 1000.0f);

        for (uint32_t i = 0; i < frames; ++i) {
            if (const uint32_t due = sequencer.advance())
                for (int s = 0; s < kNumSounds; ++s)
                    if (due & (1u << s))
                        startVoice(s, sequencer.gain(s), sequencer.tuning(s));

            fNow.reverb  += fSmooth * (settings.reverb - fNow.reverb);
            fNow.delay   += fSmooth * (settings.delay - fNow.delay);
            fNow.repeats += fSmooth * (settings.repeats - fNow.repeats);
            fNow.gain    += fSmooth * (settings.gain - fNow.gain);
            fNow.delayMs += fTimeSmooth * (delayTarget - fNow.delayMs);

            const float dry = renderVoices();
            const float echo = readEcho(fNow.delayMs);
            fEcho[fEchoPos] = flushTiny(softLimit(dry + echo * fNow.repeats));
            if (++fEchoPos == fEcho.size())
                fEchoPos = 0;

            float wetL, wetR;
            fPlate.process(dry * 0.5f, wetL, wetR);

            const float mono = dry + echo * fNow.delay;
            fLastL = mono + wetL * fNow.reverb + fResidueL;
            fLastR = mono + wetR * fNow.reverb + fResidueR;
            fResidueL = flushTiny(fResidueL * fDeclick);
            fResidueR = flushTiny(fResidueR * fDeclick);
            outL[i] = softLimit(fLastL * fNow.gain);
            outR[i] = softLimit(fLastR * fNow.gain);
        }
    }

private:
    static constexpr int   kVoices = 8;
    static constexpr float kBankRate = 22050.0f;
    static constexpr int   kUntouched = 7;           // the tuning that leaves a recording as it is
    static constexpr float kMaxDelayMs = 500.0f;
    static constexpr float kVoiceLevel = 0.32f / 32768.0f;   // 16-bit sample to one voice's share

    struct Voice {
        const fmo_sample_t* sample = nullptr;   // null = free
        uint32_t frame = 0, age = 0;
        float fraction = 0.0f, gain = 0.0f, last = 0.0f;
        float step = 0.0f;                      // recorded samples per output sample
    };

    // Tuning plays the recording slower or faster, like tape, so it keeps its character. F#, the
    // middle of the scale, is the recording itself; C is six semitones below it, B five above.
    static float speedOf(int tuning)
    {
        return tuning == 0 ? 1.0f : std::pow(2.0f, (float)(tuning - kUntouched) / 12.0f);
    }

    void startVoice(int sound, float velocity, int tuning)
    {
        Voice* v = &fVoice[0];
        for (Voice& c : fVoice) {
            if (c.sample == nullptr) { v = &c; break; }
            if (c.age < v->age) v = &c;             // all busy: the oldest gives way
        }
        if (v->sample != nullptr) {                 // fade what it was playing, don't cut it
            fResidueL += v->last;
            fResidueR += v->last;
        }
        *v = Voice();
        v->sample = &fmo_samples[sound];
        v->age = ++fAge;
        v->gain = velocity * kVoiceLevel;
        v->step = fSampleStep * speedOf(tuning);
        fLastSound = sound;
        ++fHits;
    }

    inline float renderVoices()
    {
        float sum = 0.0f;
        for (Voice& v : fVoice) {
            if (v.sample == nullptr)
                continue;
            const int16_t* d = v.sample->data;
            const uint32_t next = v.frame + 1 < v.sample->length ? v.frame + 1 : v.frame;
            const float a = d[v.frame];
            v.last = (a + ((float)d[next] - a) * v.fraction) * v.gain;
            sum += v.last;
            v.fraction += v.step;
            if (v.fraction >= 1.0f) {
                v.fraction -= 1.0f;
                if (++v.frame >= v.sample->length)
                    v.sample = nullptr;
            }
        }
        return sum;
    }

    inline float readEcho(float delay) const
    {
        const uint32_t size = (uint32_t)fEcho.size(), whole = (uint32_t)delay;
        uint32_t at = fEchoPos + size - whole;
        if (at >= size) at -= size;
        const uint32_t before = at == 0 ? size - 1 : at - 1;
        return fEcho[at] + (fEcho[before] - fEcho[at]) * (delay - (float)whole);
    }

    // Silence everything at once; what was sounding decays in a few milliseconds
    // instead of stopping dead, which would click.
    void silence()
    {
        fResidueL = fLastL;
        fResidueR = fLastR;
        clearSound();
    }

    void clearSound()
    {
        for (Voice& v : fVoice)
            v = Voice();
        fEcho.assign(fEcho.size(), 0.0f);
        fEchoPos = 0;
        fPlate.clear();
    }

    Voice fVoice[kVoices];
    Plate fPlate;
    std::vector<float> fEcho;
    uint32_t fEchoPos = 0, fAge = 0, fHits = 0;
    int fLastSound = 0;
    Settings fNow;               // smoothed; delayMs holds samples here
    float fSampleRate = kFirmwareRate, fSampleStep = 0.5f;
    float fSmooth = 0.002f, fTimeSmooth = 0.0002f, fDeclick = 0.99f;
    float fLastL = 0.0f, fLastR = 0.0f, fResidueL = 0.0f, fResidueR = 0.0f;
};

} // namespace fmo
