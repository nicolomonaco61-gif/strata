#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
// Electric discharge: strikes above one voltage, dies below a lower one, re-strikes every half cycle.
namespace scintilla {
struct Discharge {
    double sr = 192000; uint32_t rng = 1;
    float env = 0, jitter = 1, y = 0, dcX = 0, dcY = 0, spark = 0, sparkK = 0, att = 0, rel = 0, slew = 0, dcK = 0;
    bool alive = false, arc = false;
    void prepare(double rate) {
        sr = rate; auto k = [&](double s) { return float(1 - std::exp(-1 / (s * sr))); };
        att = k(0.0003); rel = k(0.018); slew = k(0.000009); sparkK = float(std::exp(-1 / (0.00012 * sr))); dcK = float(1 - 2 * 3.14159 * 15 / sr); reset(); }
    void reset(uint32_t seed = 1) { rng = seed * 2654435761u | 1u; env = y = dcX = dcY = spark = 0; jitter = 1; alive = arc = false; }
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return float(rng >> 8) / 16777216.f; }
    static float threshold(float voltage) { return std::pow(10.f, (-4.f - 44.f * voltage) / 20.f); }
    // x: band signal; drive: linear gain into the tube; thr: threshold(voltage)
    float process(float x, float drive, float thr, float voltage) {
        const float ax = std::fabs(x), v = x * drive, av = std::fabs(v);
        env += (ax - env) * (ax > env ? att : rel);
        const float e = env * drive;
        if (! alive && e > thr * jitter) alive = true;
        else if (alive && e < thr * 0.5f * jitter) { alive = false; jitter = 0.7f + 0.6f * rnd(); }
        if (! alive) arc = false;
        else {
            // the strike point follows the note a little, so decays sputter instead of fading
            const float strike = std::max(thr * 0.6f, e * (0.55f - 0.5f * voltage)) * jitter;
            if (! arc && av > strike) { arc = true; spark = (0.3f + 0.7f * rnd()) * (v > 0 ? 1.f : -1.f); }
            else if (arc && av < strike * 0.35f) { arc = false; jitter = 0.7f + 0.6f * rnd(); }
        }
        float s = 0;
        if (arc) { const float c = std::min(1.f, av / (av + 0.15f * thr + 1e-9f) + 0.1f); s = (v > 0 ? 0.8f : -0.8f) * c + 0.45f * c; }
        s += 0.5f * spark; spark *= sparkK;
        y += (s - y) * slew;
        const float out = y - dcX + dcK * dcY; dcX = y; dcY = out;
        return alive || std::fabs(out) > 1e-6f ? out * std::sqrt(0.5f * env) : 0.f; // compressed loudness
    }
};
}
