#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace scintilla {
constexpr double kPi = 3.14159265358979323846;
struct Svf { // TPT state-variable filter, stable under fast modulation
    double g = 0.1, k = 1.414, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0, lp = 0, bp = 0, hp = 0;
    void set(double f, double q, double sr) {
        g = std::tan(kPi * std::min(f, sr * 0.45) / sr); k = 1 / q;
        a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void tick(double x) {
        const double v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; lp = v2; bp = k * v1; hp = x - bp - v2; }
    void reset() { s1 = s2 = 0; }
};
struct Band { // two cascaded band-passes: unity gain and zero phase at the centre
    Svf a, b;
    void set(double f, double octaves, double sr) {
        const double p = std::pow(2.0, octaves), q = std::sqrt(p) / (p - 1) * 0.644;
        a.set(f, q, sr); b.set(f, q, sr); }
    double tick(double x) { a.tick(x); b.tick(a.bp); return b.bp; }
    void reset() { a.reset(); b.reset(); }
};
struct Lr4 { // Linkwitz-Riley 24 dB/oct; low + high is all-pass
    Svf s, l, h; double low = 0, high = 0;
    void set(double f, double sr) { for (auto* x : { &s, &l, &h }) x->set(f, 0.70710678, sr); }
    void tick(double x) { s.tick(x); l.tick(s.lp); h.tick(s.hp); low = l.lp; high = h.hp; }
    void reset() { s.reset(); l.reset(); h.reset(); }
};
struct Oversampler4 { // linear-phase FIR; up + down = 32 samples at the base rate
    static constexpr int kTaps = 129, kLatency = 32;
    static const std::array<float, kTaps>& taps() {
        static const auto t = [] {
            auto bessel = [](double x) { double s = 1, u = 1; for (int i = 1; i < 30; ++i) { u *= (x / 2 / i) * (x / 2 / i); s += u; } return s; };
            std::array<float, kTaps> h {}; double sum = 0;
            for (int i = 0; i < kTaps; ++i) {
                const double n = i - 64, w = 2 * 0.427 / 4, r = n / 64;
                h[i] = float((n == 0 ? w : std::sin(kPi * w * n) / (kPi * n)) * bessel(7 * std::sqrt(1 - r * r)) / bessel(7)); sum += h[i]; }
            for (auto& v : h) v = float(v / sum);
            return h; }();
        return t; }
    std::array<float, 66> up {}; std::array<float, 258> dn {}; int ui = 0, di = 0;
    void push(float x, float* o) {
        const auto& h = taps(); ui = (ui + 32) % 33; up[ui] = up[ui + 33] = x;
        for (int p = 0; p < 4; ++p) { float s = 0; for (int j = 0, t = p; t < kTaps; ++j, t += 4) s += h[t] * up[ui + j]; o[p] = 4 * s; } }
    float pull(const float* in) {
        const auto& h = taps(); float s = 0;
        for (int p = 0; p < 4; ++p) {
            di = (di + kTaps - 1) % kTaps; dn[di] = dn[di + kTaps] = in[p];
            if (p == 0) for (int t = 0; t < kTaps; ++t) s += h[t] * dn[di + t]; }
        return s; }
    void reset() { up.fill(0); dn.fill(0); ui = di = 0; }
};
}
