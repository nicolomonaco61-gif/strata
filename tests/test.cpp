#include "../core/Engine.h"
#include <cstdio>
#include <vector>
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
    { // strikes and output level for a 200 Hz tone, second half only
      auto tube = [](float volt, float a, float cr, float* rms = nullptr) { Discharge d; d.prepare(192000); auto s = d.setup(1, volt, cr, 0.6f, 200); double e = 0; int on = 0; for (int i = 0; i < 192000; ++i) { float y = d.process(float(a * sin(2 * kPi * 200 * i / 192000.)), s); if (i > 96000) { e += y * y; on += d.arc; } } if (rms) *rms = float(sqrt(e / 96000)); return on / 96000.; };
      float r; tube(0, 0.3f, 0.4f, &r); CHECK(r == 0, "below threshold: silent"); tube(0.6f, 0.3f, 0.4f, &r); CHECK(r > 0.1, "above threshold: rms %.2f", r);
      double full = tube(0.6f, 0.5f, 0), broken = tube(0.6f, 0.5f, 0.9f); CHECK(full > 0.7 && broken < 0.4 && broken > 0.02, "arc lit: fuzz %.2f, crumbled %.2f", full, broken); }
    { // decaying note: the arc must break up before it dies
      Discharge d; d.prepare(192000); auto s = d.setup(4, 0.6f, 0.6f, 0.6f, 400); double on[3] {}; for (int i = 0; i < 192000; ++i) { d.process(float(0.6 * exp(-i / 13000.) * sin(2 * kPi * 400 * i / 192000.)), s); int k = i < 9600 ? 0 : i < 60000 ? 1 : 2; on[k] += d.arc / (k == 0 ? 9600. : k == 1 ? 50400. : 132000.); }
      CHECK(on[0] > on[1] && on[1] > on[2], "decay crumbles %.2f > %.2f > %.2f", on[0], on[1], on[2]); }
    { // edges: same note, same measure, warm tube against a hard square
      Discharge d; d.prepare(192000); auto s = d.setup(4, 0.7f, 0.3f, 0.7f, 400); double dB[2]; for (int m = 0; m < 2; ++m) { double hi = 0, all = 0, z = 0; for (int i = 0; i < 192000; ++i) { double x = 0.5 * sin(2 * kPi * 400 * i / 192000.), y = m ? (x > 0 ? 0.5 : -0.5) : d.process(float(x), s); z += 0.23 * (y - z); if (i > 96000) { hi += (y - z) * (y - z); all += y * y; } } dB[m] = 10 * log10(hi / all); } CHECK(dB[0] < dB[1] - 6, "highs: tube %.1f dB, hard square %.1f dB", dB[0], dB[1]); }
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
    { auto at2k = [&](float feed) { Engine e; auto& p = one(e); p.freq = p.minFreq = p.maxFreq = 2000; p.feed = feed; V y = run(e, sine(50, 0.4, 96000), 512); double s = 0; for (int k = 29; k < 57; ++k) s += pow(amp(y, 50 * k, 48000), 2); return 10 * log10(s + 1e-12); };
      double a = at2k(0), b = at2k(1); CHECK(b > -40 && b > a + 10, "50 Hz burned at 2 kHz: own range %.0f dB, whole sound %.0f dB", a, b); }
    printf("%d failures\n", fails); return fails != 0;
}
