// SPDX-License-Identifier: GPL-3.0-only
// Plays one script through the original firmware engine (omni.c) and through the port,
// both at 44.1 kHz, and compares the outputs sample by sample.
//   parity.sh builds and runs it against a checkout of the firmware.
extern "C" {
#include "omni.h"
}
#include "FartEngine.hpp"

#include <cstdio>

int main()
{
    static fmo::FartEngine port;
    om_init();
    port.setSampleRate(44100.0f);

    const uint32_t block = 256, blocks = 44100 * 24 / block;
    double err = 0.0, sum = 0.0, worst = 0.0;
    for (uint32_t b = 0; b < blocks; ++b) {
        auto hit = [&](int key, int vel) { om_trigger(key, vel); port.trigger(key % 10, vel / 127.0f); };
        switch (b) {
        case 5:    hit(0, 127); break;
        case 60:   hit(13, 90); hit(4, 60); break;
        case 200:  om_set(P_DELAY, 60); port.settings.delay = 0.6f;
                   om_set(P_REVERB, 70); port.settings.reverb = 0.7f; break;
        case 210:  hit(7, 100); break;
        case 400:  om_set(P_TIME, 410); port.settings.delayMs = 410.0f;
                   om_set(P_FEEDBACK, 65); port.settings.repeats = 0.65f; break;
        case 500:  om_seq_set_tempo(133); port.sequencer.setTempo(133.0f); break;
        case 510:  om_seq_toggle_record(); port.record(true); break;
        case 530:  hit(2, 127); break;
        case 580:  hit(8, 70); break;
        case 641:  hit(5, 110); break;
        case 700:  hit(2, 40); break;
        case 1100: om_seq_toggle_record(); port.record(false); break;
        case 1900: om_seq_set_tempo(240); port.sequencer.setTempo(240.0f); break;
        case 2500: om_seq_set_tempo(41); port.sequencer.setTempo(41.0f); break;
        }
        int32_t o[2 * block];
        float l[block], r[block];
        om_render(o, block, 4096);
        port.process(l, r, block);
        for (uint32_t i = 0; i < block; ++i)
            for (int c = 0; c < 2; ++c) {
                const double want = o[2 * i + c] / 8388607.0, d = (c ? r[i] : l[i]) - want;
                err += d * d;
                sum += want * want;
                worst = std::fabs(d) > worst ? std::fabs(d) : worst;
            }
        if (om_seq_step != port.sequencer.step() || om_triggers != port.hitCount()) {
            std::printf("FAIL  loop differs at block %u: step %d/%d, hits %u/%u\n", b, om_seq_step,
                        port.sequencer.step(), om_triggers, port.hitCount());
            return 1;
        }
    }
    const double db = 10.0 * std::log10(err / sum + 1e-30);
    const bool ok = db < -90.0 && sum > 0.0;
    std::printf("%s  port vs original firmware: difference %.1f dB below the signal, worst sample %.2g, %u hits\n",
                ok ? "PASS" : "FAIL", -db, worst, port.hitCount());
    return ok ? 0 : 1;
}
