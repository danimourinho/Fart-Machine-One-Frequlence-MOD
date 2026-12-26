// SPDX-License-Identifier: GPL-3.0-only
// Plate reverb from Fart Machine One / FoMni (firmware/src/dsp/plate.h), as a class
// that runs at any sample rate. The design is J. Dattorro's ("Effect Design, Part 1",
// JAES 1997): predelay, four input diffusers, then a figure-eight tank of two halves.
#pragma once

#include "DspUtil.hpp"

#include <vector>

namespace fmo {

class DelayLine
{
public:
    void resize(int length) { fBuf.assign(length, 0.0f); fPos = 0; }
    void clear() { fBuf.assign(fBuf.size(), 0.0f); fPos = 0; }   // same size: never reallocates

    // The value written `delay` samples ago, 1..length.
    inline float tap(int delay) const
    {
        const int j = fPos - delay;
        return fBuf[j < 0 ? j + (int)fBuf.size() : j];
    }

    inline void push(float x)
    {
        fBuf[fPos] = x;
        if (++fPos >= (int)fBuf.size())
            fPos = 0;
    }

    inline float allpass(int delay, float x, float g) { return allpassCore(tap(delay), x, g); }

    // Allpass with a fractional, moving length.
    inline float allpassMod(float delay, float x, float g)
    {
        const int k = (int)delay;
        const float a = tap(k);
        return allpassCore(a + (tap(k + 1) - a) * (delay - (float)k), x, g);
    }

private:
    inline float allpassCore(float z, float x, float g)
    {
        const float v = x - g * z;
        push(flushTiny(v));
        return z + g * v;
    }

    std::vector<float> fBuf;
    int fPos = 0;
};

class Plate
{
public:
    void setSampleRate(float sr)
    {
        // The paper's lengths are for 29761 Hz; 1.4818 takes them to 44.1 kHz.
        fScale = 1.4818 * sr / kFirmwareRate;
        fPreLen = (int)(442.0 * sr / kFirmwareRate + 0.5);
        fExcursion = (float)len(16);
        fBandwidth = rateCoef(0.7f, sr);
        fDamping = rateCoef(0.62f, sr);
        fLfoInc = 0.000128f * kFirmwareRate / sr;

        const int modRoom = len(16) + 2;
        fPre.resize(fPreLen);
        for (int i = 0; i < 4; ++i) {
            fInLen[i] = len(kInput[i]);
            fIn[i].resize(fInLen[i]);
        }
        for (int s = 0; s < 2; ++s) {
            Half& h = fHalf[s];
            for (int i = 0; i < 4; ++i)
                h.len[i] = len(kTank[s][i]);
            h.apMod.resize(h.len[0] + modRoom);
            h.delay1.resize(h.len[1]);
            h.ap2.resize(h.len[2]);
            h.delay2.resize(h.len[3]);
            for (int i = 0; i < 7; ++i)
                fTap[s][i] = len(kTaps[s][i]);
        }
        clear();
    }

    void clear()
    {
        fPre.clear();
        for (DelayLine& d : fIn)
            d.clear();
        for (Half& h : fHalf) {
            h.apMod.clear(); h.delay1.clear(); h.ap2.clear(); h.delay2.clear();
            h.damp = 0.0f;
        }
        fBand = 0.0f;
        fLfoSin = 0.0f;
        fLfoCos = 1.0f;
    }

    inline void process(float in, float& outL, float& outR)
    {
        Half& l = fHalf[0];
        Half& r = fHalf[1];
        const float fromR = r.delay2.tap(r.len[3]);
        const float fromL = l.delay2.tap(l.len[3]);

        fPre.push(in);
        fBand += fBandwidth * (fPre.tap(fPreLen) - fBand);
        float x = fIn[0].allpass(fInLen[0], fBand, 0.75f);
        x = fIn[1].allpass(fInLen[1], x, 0.75f);
        x = fIn[2].allpass(fInLen[2], x, 0.625f);
        x = fIn[3].allpass(fInLen[3], x, 0.625f);

        // About 0.9 Hz, sine and cosine for the two halves.
        fLfoSin += fLfoInc * fLfoCos;
        fLfoCos -= fLfoInc * fLfoSin;

        runHalf(l, x + kDecay * fromR, fLfoSin);
        runHalf(r, x + kDecay * fromL, fLfoCos);

        outL = mixTaps(r, l, fTap[0]);
        outR = mixTaps(l, r, fTap[1]);
    }

private:
    static constexpr float kDecay = 0.5f;

    struct Half {
        DelayLine apMod, delay1, ap2, delay2;
        int len[4];
        float damp;
    };

    int len(int paperSamples) const { return (int)(paperSamples * fScale + 0.5); }

    inline void runHalf(Half& h, float x, float lfo)
    {
        h.delay1.push(h.apMod.allpassMod((float)h.len[0] + fExcursion * lfo, x, -0.7f));
        h.damp += fDamping * (h.delay1.tap(h.len[1]) - h.damp);
        h.delay2.push(h.ap2.allpass(h.len[2], h.damp * kDecay, 0.5f));
    }

    // Three taps from the far half and four from the near one, as in the paper.
    static inline float mixTaps(const Half& far, const Half& near, const int* t)
    {
        return 0.6f * (far.delay1.tap(t[0]) + far.delay1.tap(t[1]) - far.ap2.tap(t[2]) + far.delay2.tap(t[3])
                       - near.delay1.tap(t[4]) - near.ap2.tap(t[5]) - near.delay2.tap(t[6]));
    }

    static constexpr int kInput[4] = {142, 107, 379, 277};
    static constexpr int kTank[2][4] = {{672, 4453, 1800, 3720}, {908, 4217, 2656, 3163}};
    static constexpr int kTaps[2][7] = {{266, 2974, 1913, 1996, 1990, 187, 1066},
                                        {353, 3627, 1228, 2673, 2111, 335, 121}};

    DelayLine fPre, fIn[4];
    Half fHalf[2];
    int fInLen[4], fTap[2][7], fPreLen = 1;
    double fScale = 1.0;
    float fExcursion = 0.0f, fBandwidth = 0.0f, fDamping = 0.0f, fLfoInc = 0.0f;
    float fBand = 0.0f, fLfoSin = 0.0f, fLfoCos = 1.0f;
};

constexpr int Plate::kInput[4];
constexpr int Plate::kTank[2][4];
constexpr int Plate::kTaps[2][7];

} // namespace fmo
