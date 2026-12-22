#pragma once
#include "Discharge.h"
#include "Dsp.h"
#include "Movement.h"
namespace scintilla {
struct PointParams {
    bool on = false;
    float freq = 800, minFreq = 150, maxFreq = 8000;     // centre and movement area
    float width = 1, minWidth = 0.33f, maxWidth = 2;     // octaves
    float voltage = 0.6f, gainDb = 24, blend = 1, contain = 0, crumble = 0.45f;
    float feed = 0;                                      // 0 = burns its own range, 1 = burns the whole sound, emitted in its range
    Motion position, size; bool link = true;
};
struct Params {
    std::array<PointParams, 5> points;
    bool subClean = true; float subFreq = 100;
    float inputDb = 0, lowDb = 0, highDb = 0, mix = 1, outputDb = 0;
    float warmth = 0.6f, shiftOct = 0, widthScale = 1, motionAmount = 1;
    uint32_t seed = 1;
};
class Engine {
public:
    static constexpr int kLatency = Oversampler4::kLatency;
    Params params;
    std::array<float, 5> liveFreq {}, liveWidth {}, liveArc {}; // for the graph
    struct Place { double freq, width; };
    static double travel(double c, double lo, double hi, double m) { // log-space, stays inside the area
        c = std::clamp(c, lo, hi); return m >= 0 ? c * std::pow(hi / c, m) : c * std::pow(lo / c, -m); }
    // where a point is at a given song position: shared by the sound and the graph
    static Place place(const PointParams& p, const Params& g, double beats, int i) {
        const double m = moveValue(p.position, beats, g.seed, i * 2) * g.motionAmount, w = moveValue(p.link ? p.position : p.size, beats, g.seed, p.link ? i * 2 : i * 2 + 1) * g.motionAmount;
        return { std::clamp(travel(p.freq, p.minFreq, p.maxFreq, m) * std::pow(2.0, double(g.shiftOct)), 20.0, 20000.0), std::clamp(travel(p.width, p.minWidth, p.maxWidth, w) * g.widthScale, 1 / 6.0, 3.0) }; }
    void prepare(double rate) {
        sr = rate; smooth = 1 - std::exp(-1 / (0.0006 * sr / 2)); // two stages: soft start, settled in ~3 ms
        relK = float(std::exp(-1 / (0.05 * sr))); relIn = float(1 - std::exp(-1 / (0.01 * sr))); fade = float(1 - std::exp(-1 / (0.005 * sr / 2))); reset(); }
    void reset() {
        for (int c = 0; c < 2; ++c) {
            sub[c].reset(); wetHp[c].reset(); low[c].reset(); high[c].reset(); mixDry[c].fill(0); lowDelay[c].fill(0); resDelay[c].fill(0);
            for (int i = 0; i < 5; ++i) { auto& p = st[c][i]; p.band.reset(); p.back.reset(); p.os.reset(); p.arc.prepare(sr * 4); p.arc.reset(uint32_t(i + 1)); p.delay.fill(0); } }
        di = 0; count = 0; peak = 0; first = first5 = true; active.fill(false); amount.fill(0); }
    void process(float* L, float* R, int n, double beats, double bpm) {
        const double perSample = bpm / 60 / sr;
        const float to[5] { db(params.inputDb), db(params.outputDb), db(params.lowDb) - 1, db(params.highDb) - 1, params.mix };
        for (int s = 0; s < n; ++s) {
            if ((count++ & 1) == 0) update(beats + s * perSample);
            for (int k = 0; k < 5; ++k) g5[k] = first5 ? to[k] : g5[k] + (to[k] - g5[k]) * relIn; // no zipper noise
            first5 = false;
            const float in = g5[0], out = g5[1], gl = g5[2], gh = g5[3], mix = g5[4];
            float* ch[2] { L, R }; float o[2];
            for (int c = 0; c < 2; ++c) {
                float x = ch[c][s]; if (! std::isfinite(x)) x = 0;
                x = std::clamp(x * in, -8.f, 8.f);
                double lo = 0, r = x;
                if (params.subClean) { sub[c].tick(x); lo = sub[c].low; r = sub[c].high; }
                const double dry = lo + r; double wet = 0;
                double kept = 0;
                for (int i = 0; i < 5; ++i) {
                    const auto& p = params.points[i]; if (! active[i]) continue;
                    auto& q = st[c][i];
                    const double b = q.band.tick(r); r -= b;  // the next point only sees what is left
                    float u[4]; q.os.push(float(b + p.feed * dry), u);
                    for (auto& v : u) v = q.arc.process(v, tube[i]);
                    double w = q.os.pull(u);
                    const double inside = q.back.tick(w); w += std::max(p.contain, p.feed) * (inside - w);
                    kept += (1 - amount[i]) * swap(q.delay, float(b)); wet += amount[i] * w;
                    if (c == 0) liveArc[i] = q.arc.gate * std::min(1.f, 1.6f * std::sqrt(q.arc.env));
                }
                if (params.subClean) { wetHp[c].tick(wet); wet = wetHp[c].high; }
                low[c].tick(wet); high[c].tick(wet); wet += gl * low[c].lp + gh * high[c].hp;
                const double full = swap(lowDelay[c], float(lo)) + swap(resDelay[c], float(r)) + kept + wet;
                const double d = swap(mixDry[c], float(dry));
                o[c] = float((d + mix * (full - d)) * out);
            }
            di = (di + 1) % kLatency;
            peak = std::max({ std::fabs(o[0]), std::fabs(o[1]), peak * relK }); // safety limiter
            const float g = peak > 0.98f ? 0.98f / peak : 1.f;
            L[s] = o[0] * g; R[s] = o[1] * g;
        }
    }
private:
    using Delay = std::array<float, kLatency>;
    struct State { Band band, back; Oversampler4 os; Discharge arc; Delay delay {}; };
    static float db(float d) { return std::pow(10.f, d / 20); }
    double swap(Delay& d, float x) { const float y = d[di]; d[di] = x; return y; }
    void update(double beats) {
        for (int c = 0; c < 2; ++c) { sub[c].set(params.subFreq, sr); wetHp[c].set(params.subFreq, sr); low[c].set(250, 0.707, sr); high[c].set(4000, 0.707, sr); }
        for (int i = 0; i < 5; ++i) {
            const auto& p = params.points[i];
            // switching a point on or off is a short fade
            const float want = p.on ? p.blend : 0.f; amount[i] = first ? want : amount[i] + (want - amount[i]) * fade;
            const bool now = p.on || amount[i] > 1e-4f;
            if (now && ! active[i]) for (int c = 0; c < 2; ++c) { auto& q = st[c][i]; q.band.reset(); q.back.reset(); q.os.reset(); q.arc.reset(uint32_t(i + 1)); q.delay.fill(0); }
            const bool snap = first || (now && ! active[i]); active[i] = now; if (! now) { liveArc[i] = 0; continue; }
            const Place to = place(p, params, beats, i); const double f = std::log2(std::min(to.freq, sr * 0.45)), o = std::log2(to.width);
            if (snap) { lf[i] = tf[i] = f; lw[i] = tw[i] = o; }
            else { tf[i] += (f - tf[i]) * smooth; lf[i] += (tf[i] - lf[i]) * smooth; tw[i] += (o - tw[i]) * smooth; lw[i] += (tw[i] - lw[i]) * smooth; }
            const double hz = std::exp2(lf[i]), oct = std::exp2(lw[i]);
            liveFreq[i] = float(hz); liveWidth[i] = float(oct);
            // music gets quieter towards the top: lift the drive so high points still ignite
            const float drive = db(p.gainDb) * float(std::clamp(std::sqrt(hz / 300), 0.6, 6.0));
            tube[i] = st[0][i].arc.setup(drive, p.voltage, p.crumble, params.warmth, float(hz));
            for (int c = 0; c < 2; ++c) { st[c][i].band.set(hz, oct, sr); st[c][i].back.set(hz, std::min(3.0, oct * 1.3), sr); }
        }
        first = false; }
    double sr = 48000, smooth = 0; float relK = 0, peak = 0; int di = 0; unsigned count = 0; bool first = true;
    std::array<std::array<State, 5>, 2> st;
    std::array<Lr4, 2> sub, wetHp; std::array<Svf, 2> low, high; std::array<Delay, 2> mixDry {}, lowDelay {}, resDelay {};
    std::array<double, 5> lf {}, lw {}, tf {}, tw {}; std::array<Discharge::Setup, 5> tube {}; std::array<float, 5> amount {}, g5 {}; std::array<bool, 5> active {}; float relIn = 0, fade = 0; bool first5 = true;
};
}
