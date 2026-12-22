#include "../core/Engine.h"
#include <cstdio>
using namespace scintilla; int fails = 0;
#define CHECK(c, ...) do { bool pass_ = (c); if (!pass_) ++fails; printf("%s  %s  ", pass_ ? "ok  " : "FAIL", #c); printf(__VA_ARGS__); puts(""); } while (0)
using V = std::vector<float>;
V sine(double f, double a, int n, double sr = 48000) { V v(n); for (int i = 0; i < n; ++i) v[i] = float(a * sin(2 * kPi * f * i / sr)); return v; }
double amp(const V& v, double f, int from, double sr = 48000) { double s = 0, c = 0; int n = int(v.size()) - from; for (int i = from; i < (int) v.size(); ++i) { s += v[i] * sin(2 * kPi * f * i / sr); c += v[i] * cos(2 * kPi * f * i / sr); } return 2 * sqrt(s * s + c * c) / n; }
V run(Engine& e, V l, int block, V* right = nullptr, double sr = 48000) { V r = right ? *right : l; e.prepare(sr); for (int i = 0; i < (int) l.size(); i += block) { int n = std::min(block, int(l.size()) - i); e.process(&l[i], &r[i], n, i * 140.0 / 60 / sr, 140); } if (right) *right = r; return l; }
int main() {
    { Motion m; m.smooth = false; m.pattern = { -1, 0, 1 }; m.stepBeats = 1;
      CHECK(moveValue(m, 0.99, 1, 0) == -1 && moveValue(m, 2.0, 1, 0) == 1 && moveValue(m, -1, 1, 0) == 1, "steps, wrap, negative");
      m.smooth = true; CHECK(std::fabs(moveValue(m, 0.5, 1, 0) + 0.5) < 1e-6, "smooth midpoint");
      m.random = true; m.irregularity = 1; bool range = true, cont = true; float last = moveValue(m, 0, 5, 0);
      for (int i = 1; i < 200000; ++i) { float v = moveValue(m, i * 0.001, 5, 0); range &= std::fabs(v) <= 1; cont &= std::fabs(v - last) < 0.06f; last = v; }
      CHECK(range && cont, "random smooth is bounded and continuous"); CHECK(moveValue(m, 12.3, 5, 0) == moveValue(m, 12.3, 5, 0) && moveValue(m, 12.3, 5, 0) != moveValue(m, 12.3, 6, 0), "repeatable, seed changes it"); }
    { auto duty = [](float volt, float a) { Discharge d; d.prepare(192000); float t = Discharge::threshold(volt); int on = 0; for (int i = 0; i < 192000; ++i) { d.process(float(a * sin(2 * kPi * 200 * i / 192000.)), 1, t, volt); on += d.arc; } return on / 192000.; };
      CHECK(duty(0.f, 0.3f) == 0, "below threshold: silent"); double lo = duty(0.2f, 0.6f), hi = duty(1, 0.6f); CHECK(lo > 0 && lo < hi && hi > 0.85, "conduction %.2f < %.2f", lo, hi); }
    auto one = [](Engine& e) -> PointParams& { auto& p = e.params.points[0]; p.on = true; return p; };
    { Engine e; e.params.subClean = false; for (auto& p : e.params.points) { p.on = true; p.blend = 0; p.position.random = true; p.position.smooth = false; p.position.stepBeats = 0.125; }
      V x = sine(700, 0.4, 48000), y = run(e, x, 512); double m = 0; for (int i = 32; i < 48000; ++i) m = std::max(m, std::fabs(double(y[i] - x[i - 32]))); CHECK(m < 1e-5, "blend 0 null, max err %.1e", m); }
    { V x = sine(45, 0.5, 96000), h = sine(1500, 0.2, 96000); for (int i = 0; i < 96000; ++i) x[i] += h[i]; Engine e; auto& p = one(e); p.minFreq = 40; p.position.stepBeats = 1; V y = run(e, x, 512); double d = 20 * log10(amp(y, 45, 24000) / 0.5); CHECK(std::fabs(d) < 0.5, "sub change %.2f dB", d); }
    { // jumps at 1/32 with the arc unlit: only the filters move, so a sudden bend in the output would be a click
      Engine e; auto& p = one(e); p.voltage = 0; p.gainDb = -40; p.position.smooth = false; p.position.stepBeats = 0.125; V y = run(e, sine(300, 0.5, 96000), 512); double m = 0; for (int i = 2000; i < 96000; ++i) m = std::max(m, std::fabs(double(y[i] - 2 * y[i - 1] + y[i - 2]))); CHECK(m < 0.03, "no discontinuity: bend %.4f (sine at 0.5; a raw jump is ~0.5)", m); }
    { Engine e; for (auto& p : e.params.points) p.on = true; V y = run(e, V(48000, 0), 512); double m = 0; for (float v : y) m = std::max(m, std::fabs(double(v))); CHECK(m == 0, "silence"); 
      V x = sine(100, 50, 48000); x[500] = NAN; x[900] = INFINITY; y = run(e, x, 512); bool ok = true; for (float v : y) ok &= std::isfinite(v) && std::fabs(v) <= 1; CHECK(ok, "bad input stays finite");
      V r = sine(220, 0.5, 48000); y = run(e, r, 512, &r); CHECK(y == r, "mono stays mono"); }
    for (double sr : { 44100., 96000. }) { Engine a, b; for (auto* e : { &a, &b }) { auto& p = one(*e); p.position.random = true; p.position.smooth = false; } V x = sine(500, 0.4, 40000, sr), y = run(a, x, 512, nullptr, sr), z = run(b, x, 37, nullptr, sr); double m = 0, pk = 0; for (int i = 0; i < 40000; ++i) { m = std::max(m, std::fabs(double(y[i] - z[i]))); pk = std::max(pk, std::fabs(double(y[i]))); } CHECK(m < 1e-3 && pk > 0.1, "block split at %.0f: err %.1e", sr, m); }
    printf("%d failures\n", fails); return fails != 0;
}
