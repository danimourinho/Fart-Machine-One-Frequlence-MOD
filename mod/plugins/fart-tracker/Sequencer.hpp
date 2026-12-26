// SPDX-License-Identifier: GPL-3.0-only
// One bar of 16 sixteenth-notes, recorded live and quantised to the nearest step.
// Behaviour follows Fart Machine One's firmware (firmware/src/dsp/omni.c).
#pragma once

#include <cstdint>
#include <cstring>

namespace fmo {

template <int kSounds>
class Sequencer
{
public:
    static constexpr int kSteps = 16;

    bool playing() const { return fPlaying; }
    bool recording() const { return fRecording; }
    int  step() const { return fStep; }

    void setSampleRate(double sr) { fStepLength = sr * 60.0; }
    void setTempo(float bpm) { fIncrement = (double)bpm * 4.0; }   // four sixteenths a beat

    // start() leaves step 1 due: the next advance() call reports it.
    void start() { fPlaying = true; fStep = 0; fPhase = 0.0; fStepDue = true; }

    void stop()
    {
        fPlaying = fRecording = fStepDue = false;
        fStep = 0;
        fPhase = 0.0;
        std::memset(fSkip, 0, sizeof(fSkip));
    }

    void setRecording(bool on) { fRecording = on; }

    void erase()
    {
        std::memset(fMask, 0, sizeof(fMask));
        std::memset(fSkip, 0, sizeof(fSkip));
    }

    // Store a live hit on the nearest step. A hit rounded up to the coming step has
    // just been heard, so that step stays silent for it once and joins on the next lap.
    void record(int sound, float gain, int tuning)
    {
        const bool early = fPhase >= fStepLength * 0.5;
        const int target = early ? (fStep + 1) % kSteps : fStep;
        fMask[target] |= 1u << sound;
        fGain[target][sound] = gain;
        fTuning[target][sound] = (uint8_t)tuning;
        if (early)
            fSkip[target] |= 1u << sound;
    }

    // Call once per sample, before rendering it. Returns the sounds due now as a bitmask.
    inline uint32_t advance()
    {
        if (! fPlaying)
            return 0;
        if (fPhase >= fStepLength) {
            fPhase -= fStepLength;
            fStep = (fStep + 1) % kSteps;
            fStepDue = true;
        }
        fPhase += fIncrement;
        if (! fStepDue)
            return 0;
        fStepDue = false;
        const uint32_t due = fMask[fStep] & ~fSkip[fStep];
        fSkip[fStep] = 0;
        return due;
    }

    float gain(int sound) const { return fGain[fStep][sound]; }
    int   tuning(int sound) const { return fTuning[fStep][sound]; }

private:
    double fStepLength = 44100.0 * 60.0;   // phase units in one sixteenth
    double fIncrement = 480.0;
    double fPhase = 0.0;
    int  fStep = 0;
    bool fPlaying = false, fRecording = false, fStepDue = false;
    uint32_t fMask[kSteps] = {};
    uint32_t fSkip[kSteps] = {};
    float fGain[kSteps][kSounds] = {};
    uint8_t fTuning[kSteps][kSounds] = {};
};

} // namespace fmo
