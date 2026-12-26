// SPDX-License-Identifier: GPL-3.0-only
// Follows a guitar or bass, one note at a time, and reports each new note once.
//
//   input -> DC block -> low-pass -> decimate -> pitch (normalised autocorrelation, McLeod 2005)
//         \-> level -> attacks, gate
//
// A picked note is reported as soon as the analysis window holds nothing but that note and
// two readings agree. A new pitch without an attack (hammer-on, slide) has to hold for longer.
#pragma once

#include "DspUtil.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace fmo {

class NoteTracker
{
public:
    enum Instrument { kGuitar = 0, kBass = 1 };

    // Allocates. Not for the audio thread.
    void setSampleRate(float sr)
    {
        fSampleRate = sr;
        fHistory.assign(kHistory * 2, 0.0f);
        fScore.assign(kMaxLag + 2, 0.0f);
        fCombed.assign(kMaxLag * 2 + 2, 0.0f);
        configure();
    }

    void setInstrument(Instrument i)
    {
        if (i == fInstrument)
            return;
        fInstrument = i;
        configure();
    }

    // The quietest peak that counts as playing, linear.
    void setThreshold(float peak) { fThreshold = peak; }

    void reset()
    {
        std::fill(fHistory.begin(), fHistory.end(), 0.0f);
        fWrite = fUntilDecimated = fUntilAnalysis = 0;
        fDcIn = fDcOut = 0.0f;
        for (Biquad& b : fLowPass) b.clear();
        fHopPeak = 0.0f;
        std::fill(fPeaks, fPeaks + kPast, 0.0f);
        fNote = fCandidate = 0;
        fAgree = 0;
        fPending = fOpen = fSteady = fOverRinging = false;
        fLag = fLagBefore = 0.0f;
        fSinceAttack = 1 << 20;
        fAttackPeak = 0.0f;
    }

    // One input sample. True when a new note has just been recognised: read note() and peak().
    inline bool push(float x)
    {
        fDcOut = flushTiny(x - fDcIn + fDcPole * fDcOut);
        fDcIn = x;
        const float low = fLowPass[1].process(fLowPass[0].process(fDcOut));
        fHopPeak = std::max(fHopPeak, std::fabs(fDcOut));
        if (--fUntilDecimated > 0)
            return false;
        fUntilDecimated = fDecimation;
        fHistory[fWrite] = fHistory[fWrite + kHistory] = low;
        fWrite = (fWrite + 1) & (kHistory - 1);
        if (--fUntilAnalysis > 0)
            return false;
        fUntilAnalysis = kHop;
        return analyse();
    }

    int   note() const { return fNote; }            // MIDI number of the sounding note, 0 = none
    float peak() const { return fAttackPeak; }      // loudest sample since its attack
    bool  open() const { return fOpen; }            // the input is above the threshold

private:
    static constexpr int kHistory = 1024;           // decimated samples, a power of two
    static constexpr int kMaxLag = 256;
    static constexpr int kHop = 32;                 // decimated samples between readings
    static constexpr int kPast = 16;                // hops of envelope history
    static constexpr float kClear = 0.92f;          // how periodic a note has to be, 0..1
    static constexpr float kClearOverRinging = 0.88f;   // the same, over strings that still ring
    static constexpr int   kAgree = 2;              // readings in a row that have to agree
    static constexpr float kLouder = 1.5f;          // level jump that marks an attack
    static constexpr float kBroken = 0.15f;         // see broken()
    static constexpr float kPickedAgain = 0.45f;    // level that a repeated note needs, against before
    static constexpr float kRefractory = 0.075f;    // seconds between attacks, at least
    static constexpr float kFirstPeak = 0.78f;      // share of the best score that the first peak needs

    struct Biquad {
        float b0 = 1.0f, a1 = 0.0f, a2 = 0.0f, s1 = 0.0f, s2 = 0.0f;
        void clear() { s1 = s2 = 0.0f; }
        void lowPass(float hz, float q, float sr)
        {
            const float k = std::tan(3.14159265f * hz / sr), n = 1.0f / (1.0f + k / q + k * k);
            b0 = k * k * n;
            a1 = 2.0f * (k * k - 1.0f) * n;
            a2 = (1.0f - k / q + k * k) * n;
        }
        inline float process(float x)
        {
            const float y = b0 * x + s1;
            s1 = flushTiny(2.0f * b0 * x - a1 * y + s2);
            s2 = flushTiny(b0 * x - a2 * y);
            return y;
        }
    };

    void configure()
    {
        const bool bass = fInstrument == kBass;
        fDecimation = std::max(1, (int)(fSampleRate / (bass ? 6000.0f : 12000.0f) + 0.5f));
        fRate = fSampleRate / (float)fDecimation;
        fLongest = std::min(kMaxLag, (int)(fRate / (bass ? 29.0f : 62.0f)) + 1);    // below low B, below drop C
        fWindow = (int)(fRate * (bass ? 0.026f : 0.0135f));
        fHighest = bass ? 72 : 90;                                                  // C5, F#6
        fEnvelopeHops = std::max(2, (int)(fRate / (bass ? 40.0f : 80.0f) / kHop + 0.99f));
        const float cutoff = bass ? 800.0f : 2000.0f;
        fLowPass[0].lowPass(cutoff, 0.5412f, fSampleRate);
        fLowPass[1].lowPass(cutoff, 1.3066f, fSampleRate);
        fDcPole = 1.0f - 6.2831853f * 15.0f / fSampleRate;
        fTimeout = (int)(fRate * (bass ? 0.30f : 0.20f));
        fHold = (int)(fRate * (bass ? 0.045f : 0.030f)) / kHop;
        fRefractory = (int)(fRate * kRefractory);
        reset();
    }

    bool analyse()
    {
        followEnvelopes();
        if (! fOpen) {
            fNote = fCandidate = 0;
            fPending = fSteady = fOverRinging = false;
            fLag = fLagBefore = 0.0f;
            return false;
        }

        float lag = 0.0f;
        bool clear = findLag(&fHistory[fWrite + kHistory], lag) >= kClear;
        float settled = (float)fWindow + lag;       // samples until the window holds only the new note
        bool combed = false;
        fSteady = clear;
        if (fPending && fLag > 0.0f && (! clear || isBlend(lag))) {
            float other = 0.0f;
            if (findLag(withoutRinging(), other) >= kClearOverRinging) {
                combed = clear = true;
                lag = other;
                settled = (float)fWindow + lag + fLag + fLagBefore;
            } else if (fSinceAttack < fTimeout / 2) {
                clear = false;                      // later it can only be a real, lower note
            }
        }
        const float pitch = clear ? 69.0f + 12.0f * std::log2(fRate / lag / 440.0f) : 0.0f;
        if (! clear || pitch > (float)fHighest + 0.5f) {
            fAgree = 0;
            fCandidate = 0;
            fPending = fPending && fSinceAttack < fTimeout;
            return false;
        }

        const int nearest = (int)(pitch + 0.5f);
        fAgree = nearest == fCandidate ? fAgree + 1 : 1;
        fCandidate = nearest;
        if (! fPending && nearest == fNote) {
            fLag = lag;                             // follow bends and vibrato
            fOverRinging = false;
        }

        if (fPending) {
            if (fAgree < kAgree || (float)fSinceAttack < settled)
                return false;
        } else {
            // While older strings ring along, only an attack makes a new note.
            // Bends and vibrato stay on the note; a decaying string may seem to jump by an octave.
            const float moved = std::fabs(pitch - (float)fNote);
            if (fOverRinging || fAgree < fHold || (fNote != 0 && (moved < 0.7f || isOvertone(std::abs(nearest - fNote)))))
                return false;
            if (fNote == 0 && fSinceAttack >= fTimeout)
                fAttackPeak = fPeaks[fPast];
        }
        // A damped string and a fading one also stop repeating, but they don't get louder.
        const bool same = fPending && nearest == fNote && recent(fPeaks) < kPickedAgain * fLevelBefore;
        fPending = false;
        if (nearest != fNote)
            fLagBefore = fLag;
        fOverRinging = combed;
        fNote = nearest;
        fLag = lag;
        return ! same;
    }

    static bool isOvertone(int semitones)
    {
        return semitones == 12 || semitones == 19 || semitones == 24;
    }

    // Two strings together repeat at a common, longer period: that is not a note.
    bool isBlend(float lag) const
    {
        const float times = lag / fLag, whole = std::floor(times + 0.5f);
        return whole >= 2.0f && whole <= 4.0f && std::fabs(times - whole) < 0.02f * whole;
    }

    // Opens and closes the gate, and spots attacks: a jump in level, or a waveform that
    // stops repeating at the note's period (a string picked again while it still rings).
    void followEnvelopes()
    {
        fSinceAttack = std::min(fSinceAttack + kHop, 1 << 20);
        const float before = recent(fPeaks);
        fPast = (fPast + 1) % kPast;
        fPeaks[fPast] = fHopPeak;
        const float level = recent(fPeaks);
        const bool wasOpen = fOpen;
        fOpen = level > (fOpen ? fThreshold * 0.3f : fThreshold);

        const bool attack = fOpen && (! wasOpen || fHopPeak > kLouder * before
                                      || (fNote != 0 && fSteady && ! fPending && broken() > kBroken));
        if (attack && fSinceAttack > fRefractory) {
            fPending = true;
            fSinceAttack = kHop;
            fAttackPeak = 0.0f;
            fLevelBefore = before;
            fAgree = 0;
        }
        if (fSinceAttack < fTimeout)
            fAttackPeak = std::max(fAttackPeak, fHopPeak);
        fHopPeak = 0.0f;
    }

    // How far the newest hop is from repeating the note's last period: 0 = exactly, 1 = unrelated.
    float broken() const
    {
        const int whole = (int)fLag;
        const float part = fLag - (float)whole;
        const float* const now = &fHistory[fWrite + kHistory - kHop];
        const float* const then = now - whole;
        float change = 0.0f, energy = 1e-12f;
        for (int i = 0; i < kHop; ++i) {
            const float e = now[i] - (then[i] + (then[i - 1] - then[i]) * part);
            change += e * e;
        }
        const float* const window = now + kHop - fWindow;
        for (int i = 0; i < fWindow; ++i)
            energy += window[i] * window[i];
        return change * (float)fWindow / (2.0f * (float)kHop * energy);
    }

    // Loudest hop over about one period of a low string.
    float recent(const float* hops) const
    {
        float m = 0.0f;
        for (int i = 0; i < fEnvelopeHops; ++i)
            m = std::max(m, hops[(fPast + 2 * kPast - i) % kPast]);
        return m;
    }

    // The newest samples with the last two notes combed out, so that a new string can be heard
    // over strings that still ring. Returns the end of the filtered samples.
    const float* withoutRinging()
    {
        const int count = fWindow + fLongest + 1;
        const float* const x = &fHistory[fWrite + kHistory - count];
        const int a = (int)(fLag + 0.5f), b = (int)(fLagBefore + 0.5f);
        for (int i = 0; i < count; ++i)
            fCombed[i] = b == 0 ? x[i] - x[i - a] : x[i] - x[i - a] - x[i - b] + x[i - a - b];
        return &fCombed[count];
    }

    // The period of the newest fWindow samples, in decimated samples. Returns its score, 0..1.
    // `end` points past the newest sample; fWindow + fLongest samples before it are read.
    float findLag(const float* end, float& lag)
    {
        const float* const now = end - fWindow;                              // the window, oldest first
        float energy = 1e-12f;
        for (int i = 0; i < fWindow; ++i)
            energy += now[i] * now[i];
        float energyThen = energy;

        float best = 0.0f;
        bool pastFirstDip = false;
        for (int t = 1; t <= fLongest; ++t) {
            const float* const then = now - t;
            float sum = 0.0f;
            for (int i = 0; i < fWindow; ++i)
                sum += now[i] * then[i];
            energyThen += then[0] * then[0] - then[fWindow] * then[fWindow];
            fScore[t] = 2.0f * sum / (energy + std::max(energyThen, 0.0f));
            pastFirstDip = pastFirstDip || fScore[t] < 0.0f;
            if (pastFirstDip)
                best = std::max(best, fScore[t]);
            else
                fScore[t] = 0.0f;
        }

        for (int t = 2; t < fLongest; ++t) {
            const float a = fScore[t - 1], b = fScore[t], c = fScore[t + 1];
            if (b < best * kFirstPeak || b < a || b < c || b <= 0.0f)
                continue;
            const float bend = a - 2.0f * b + c;
            lag = (float)t + (bend < 0.0f ? 0.5f * (a - c) / bend : 0.0f);
            return b;
        }
        return 0.0f;
    }

    Instrument fInstrument = kGuitar;
    float fSampleRate = 48000.0f, fRate = 12000.0f, fThreshold = 0.005f;
    std::vector<float> fHistory, fScore, fCombed;
    Biquad fLowPass[2];
    float fPeaks[kPast] = {};
    float fDcPole = 0.998f, fDcIn = 0.0f, fDcOut = 0.0f;
    float fHopPeak = 0.0f, fAttackPeak = 0.0f, fLevelBefore = 0.0f, fLag = 0.0f, fLagBefore = 0.0f;
    int fDecimation = 4, fLongest = 172, fWindow = 162, fHighest = 90, fEnvelopeHops = 5;
    int fTimeout = 2400, fHold = 11, fRefractory = 600;             // decimated samples; fHold in hops
    int fWrite = 0, fUntilDecimated = 0, fUntilAnalysis = 0, fPast = 0;
    int fSinceAttack = 0, fNote = 0, fCandidate = 0, fAgree = 0;
    bool fPending = false, fOpen = false, fSteady = false, fOverRinging = false;
};

} // namespace fmo
