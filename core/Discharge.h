#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
// Gas tube as a relaxation circuit: the signal charges a capacitor, the gas strikes, the charge drains,
// the arc dies and the cycle restarts. Strong signal = continuous fuzz; weak = sparse, crumbling pulses.
// An output transformer rounds the edges and adds even harmonics.
namespace scintilla {
struct Discharge {
    struct Setup { float drive = 1, thr = 0.1f, crumble = 0.4f, charge = 0.02f, lp = 0.2f, warmth = 0.6f; };
    double sr = 192000; uint32_t rng = 1;
    float att = 0, rel = 0, drain = 0, gateK = 0, driftK = 0, dcK = 0;
    float env = 0, q = 0, jitter = 1, drift = 0, gate = 0, l1 = 0, l2 = 0, dcX = 0, dcY = 0;
    bool alive = false, arc = false; unsigned strikes = 0;
    float k(double s) const { return float(1 - std::exp(-1 / (s * sr))); }
    void prepare(double rate) { sr = rate; att = k(0.001); rel = k(0.06); drain = k(0.00014); gateK = k(0.0006); driftK = k(0.02); dcK = float(1 - 6.28318 * 25 / sr); reset(); }
    void reset(uint32_t seed = 1) { rng = seed * 2654435761u | 1u; env = q = drift = gate = l1 = l2 = dcX = dcY = 0; jitter = 1; alive = arc = false; strikes = 0; }
    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return float(rng >> 8) / 16777216.f; }
    static float sat(float x) { x = std::clamp(x, -3.f, 3.f); return x * (27 + x * x) / (27 + 9 * x * x); }
    static float threshold(float voltage) { return std::pow(10.f, (-4.f - 44.f * voltage) / 20.f); }
    // hz: centre of the point. Charging speed and transformer bandwidth follow it.
    Setup setup(float drive, float voltage, float crumble, float warmth, float hz) const {
        const double lp = std::clamp(double(hz) * (4.5 - 2.5 * warmth), 11000 - 8800.0 * warmth, 16000.0);
        return { drive, threshold(voltage), crumble, k(0.00055 * std::pow(600.0 / hz, 0.45)), float(1 - std::exp(-6.28318 * lp / sr)), warmth }; }
    float process(float x, const Setup& p) {
        const float ax = std::fabs(x); env += (ax - env) * (ax > env ? att : rel);
        const float e = env * p.drive;
        if (! alive && e > p.thr * jitter) alive = true; else if (alive && e < p.thr * 0.5f * jitter) alive = false;
        gate += ((alive ? 1.f : 0.f) - gate) * gateK;
        if (! alive && gate < 1e-4f) { arc = false; q = 0; gate = 0; }
        drift += ((rnd() - 0.5f) * 3 - drift) * driftK;
        // the loudness reference lags the note, so a decaying note runs out of charge and breaks up
        const float a = x * p.drive / std::max(p.thr, e);
        const float src = sat(2.4f * a + 0.25f) - 0.2466f;
        const float strike = (0.12f + 0.38f * p.crumble) * jitter * (1 + drift), hold = strike * (0.05f + 0.5f * p.crumble);
        q += (src + 0.35f * p.crumble * std::fabs(src) - q) * p.charge;
        if (! arc && std::fabs(q) > strike) { arc = true; ++strikes; }
        float cur = 0;
        if (arc) { cur = sat(4 * q); q -= q * drain; if (std::fabs(q) < hold) { arc = false; jitter = 1 + 0.8f * p.crumble * (rnd() - 0.5f); } }
        const float s = (cur + 0.55f * (1 - p.crumble) * src) * gate;
        l1 += (s - l1) * p.lp; l2 += (l1 - l2) * p.lp;
        const float t = (1 + p.warmth) * l2, bias = 0.35f * p.warmth, y = (sat(t + bias) - sat(bias)) / (1 + 0.4f * p.warmth);
        const float out = y - dcX + dcK * dcY; dcX = y; dcY = out;
        return gate > 0 || std::fabs(out) > 1e-6f ? out * 1.5f * std::sqrt(0.5f * env) : 0.f;
    }
};
}
