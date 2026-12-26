// SPDX-License-Identifier: GPL-3.0-only
// Small shared DSP helpers. No libm calls per sample.
#pragma once

#include <cmath>

namespace fmo {

// The rate the original firmware runs at; its per-sample constants are defined there.
static constexpr float kFirmwareRate = 44100.0f;

static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

// Keep decaying feedback paths out of the subnormal range.
static inline float flushTiny(float x) { return (x < 1e-15f && x > -1e-15f) ? 0.0f : x; }

// A one-pole coefficient given per sample at 44.1 kHz, converted to another rate
// so that the time constant stays the same.
static inline float rateCoef(float at44k1, float sampleRate)
{
    if (sampleRate == kFirmwareRate)
        return at44k1;
    return 1.0f - std::pow(1.0f - at44k1, kFirmwareRate / sampleRate);
}

// Linear up to 0.8, then bends smoothly towards 0.98 and never passes it.
// The firmware clipped hard at 0.98; below 0.8 the two are identical.
static inline float softLimit(float x)
{
    const float knee = 0.8f, room = 0.18f;
    const float a = std::fabs(x);
    if (a <= knee)
        return x;
    float t = (a - knee) / room;
    t = t >= 3.0f ? 1.0f : t * (27.0f + t * t) / (27.0f + 9.0f * t * t);
    const float y = knee + room * t;
    return x < 0.0f ? -y : y;
}

} // namespace fmo
