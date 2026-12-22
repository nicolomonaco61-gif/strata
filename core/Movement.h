#pragma once
#include <cmath>
#include <cstdint>
#include <array>
#include <initializer_list>
// Movement as a pure function of song position: loops, jumps and exports always agree.
namespace scintilla {
struct Pattern { // fixed storage: safe to copy on the audio thread
    std::array<float, 32> v {}; int n = 0;
    Pattern(std::initializer_list<float> l = {}) { for (float x : l) if (n < 32) v[size_t(n++)] = x; }
};
struct Motion {
    bool hold = false, random = false, smooth = true;
    double stepBeats = 0.5;              // duration of one step (1/8 = 0.5 beats)
    float irregularity = 0;              // 0 = on the grid, 1 = free timing (random only)
    Pattern pattern { -1, 1 }; // 1..32 steps in [-1,1]
};
inline float hash01(uint32_t seed, int stream, int64_t i) {
    uint64_t z = (uint64_t(seed) << 32) ^ (uint64_t(uint32_t(stream)) * 0x9E3779B97F4A7C15ull) ^ (uint64_t(i) * 0xD1B54A32D192ED03ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
    return float(z >> 40) / 16777216.f;
}
inline float moveValue(const Motion& m, double beats, uint32_t seed, int stream) {
    if (m.hold) return 0;
    const double t = beats / m.stepBeats;
    int64_t i = (int64_t) std::floor(t);
    auto edge = [&](int64_t k) { // jitter < half a step each way, so edges never swap order
        return double(k) + (m.random ? m.irregularity * 0.9 * (hash01(seed, stream + 1000, k) - 0.5) : 0.0); };
    if (t < edge(i)) --i; else if (t >= edge(i + 1)) ++i;
    auto value = [&](int64_t k) {
        if (m.random) return 2.f * hash01(seed, stream, k) - 1.f;
        const int64_t n = m.pattern.n;
        return n ? m.pattern.v[size_t(((k % n) + n) % n)] : 0.f; };
    const float a = value(i);
    if (! m.smooth) return a;
    const double e0 = edge(i), e1 = edge(i + 1);
    float u = float((t - e0) / (e1 - e0)); u = u * u * (3 - 2 * u);
    return a + (value(i + 1) - a) * u;
}
}
