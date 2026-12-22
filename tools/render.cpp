// render <preset> <bpm> in.f32 out.f32   (48 kHz interleaved stereo float)
#include "../core/Engine.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
using namespace scintilla;
static PointParams pt(float f, float lo, float hi, float w, float volt, float gain, float blend, double step, bool rnd, bool smooth, Pattern pat = {}) {
    PointParams p; p.on = true; p.freq = f; p.minFreq = lo; p.maxFreq = hi; p.width = w; p.minWidth = 0.4f; p.maxWidth = 2.2f; p.voltage = volt; p.gainDb = gain; p.blend = blend;
    p.position.stepBeats = step; p.position.random = rnd; p.position.smooth = smooth; if (pat.n > 0) p.position.pattern = pat; return p; }
static Params preset(const std::string& n) {
    Params q; auto& p = q.points;
    if (n == "bass-fluid") p[0] = pt(600, 160, 5000, 1.2f, 0.65f, 26, 1, 2, false, true, { -1, 1, -0.4f, 0.7f });
    else if (n == "bass-hard") p[0] = pt(600, 160, 6000, 1.0f, 0.4f, 26, 1, 0.5, false, false, { -1, 0.3f, -0.5f, 1, -0.8f, 0.6f, 0, 0.9f });
    else if (n == "drums-random") p[0] = pt(1200, 250, 8000, 1.3f, 0.45f, 26, 1, 0.5, true, false);
    else if (n == "melody-drift") { p[0] = pt(1200, 300, 6000, 1.0f, 0.55f, 26, 1, 1, true, true); p[0].link = false; p[0].size.random = true; p[0].size.smooth = false; p[0].size.stepBeats = 0.5; }
    else if (n == "bass-swarm") {
        p[0] = pt(250, 130, 600, 0.8f, 0.7f, 24, 1, 1, false, true); p[1] = pt(700, 300, 1800, 0.7f, 0.5f, 26, 1, 0.5, true, false);
        p[2] = pt(1500, 700, 4000, 0.7f, 0.5f, 26, 1, 0.75, true, true); p[3] = pt(3000, 1500, 7000, 0.6f, 0.4f, 28, 0.9f, 0.25, true, false); p[4] = pt(6000, 3000, 12000, 0.6f, 0.4f, 28, 0.8f, 1.5, true, true); }
    else if (n.rfind("808", 0) == 0) { q.subFreq = 60; q.points[0] = pt(260, 110, 1400, 1.8f, 0.6f, 30, 1, 1, false, true, { -1, 0.6f, -0.3f, 1 }); p[0].feed = 0.4f; p[1] = pt(1100, 450, 4000, 1.2f, 0.5f, 30, 0.9f, 0.5, true, true); p[1].feed = 1; }
    else if (n.rfind("reese", 0) == 0) { q.subFreq = 60; p[0] = pt(300, 120, 1800, 1.8f, 0.6f, 30, 1, 2, false, true, { -1, 1, -0.5f, 0.5f }); p[0].feed = 0.4f; p[1] = pt(1400, 600, 5000, 1.2f, 0.5f, 30, 0.9f, 0.5, true, false); p[1].feed = 1; }
    else if (n.rfind("loop", 0) == 0) { q.inputDb = -6; p[0] = pt(500, 160, 2500, 2.0f, 0.5f, 28, 1, 0.5, true, false); p[1] = pt(2500, 1000, 7000, 1.4f, 0.5f, 28, 0.8f, 0.25, true, false); p[1].feed = 0.3f; }
    else if (n.rfind("bass", 0) == 0) { p[0] = pt(420, 150, 3500, 1.8f, 0.6f, 26, 1, 1, false, true, { -1, 1, -0.4f, 0.7f }); p[1] = pt(1500, 600, 5000, 1.2f, 0.5f, 26, 0.8f, 0.5, true, false); }
    else if (n.rfind("drums", 0) == 0) p[0] = pt(900, 180, 5000, 2.0f, 0.5f, 28, 1, 0.5, true, false);
    else if (n.rfind("melody", 0) == 0) { p[0] = pt(900, 300, 4500, 1.6f, 0.6f, 26, 1, 1, true, true); p[1] = pt(2200, 1200, 6000, 1.0f, 0.5f, 26, 0.7f, 0.75, true, true); }
    else { fprintf(stderr, "unknown preset\n"); exit(2); }
    if (n.find("-warm") != n.npos) { q.warmth = 0.8f; for (auto& x : p) x.crumble = 0.2f; }
    if (n.find("-broken") != n.npos) { q.warmth = 0.7f; for (auto& x : p) x.crumble = 0.7f; }
    return q; }
int main(int c, char** v) {
    if (c != 5) { fprintf(stderr, "render <preset> <bpm> in.f32 out.f32\n"); return 2; }
    Engine e; e.params = preset(v[1]); e.prepare(48000); const double bpm = atof(v[2]);
    FILE* f = fopen(v[3], "rb"); if (! f) { perror(v[3]); return 1; } std::vector<float> l, r; float x[2]; while (fread(x, 4, 2, f) == 2) { l.push_back(x[0]); r.push_back(x[1]); } fclose(f);
    const size_t n = l.size(); l.resize(n + Engine::kLatency); r.resize(n + Engine::kLatency); int lit = 0, blocks = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < l.size(); i += 256) { const int b = int(std::min<size_t>(256, l.size() - i)); e.process(&l[i], &r[i], b, i * bpm / 60 / 48000, bpm); lit += e.liveArc[0] > 0; ++blocks; }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    f = fopen(v[4], "wb"); if (! f) { perror(v[4]); return 1; } for (size_t i = Engine::kLatency; i < l.size(); ++i) { x[0] = l[i]; x[1] = r[i]; fwrite(x, 4, 2, f); } fclose(f);
    printf("%s: cpu %.1f%%, arc 1 lit %.0f%%\n", v[1], 100 * s / (n / 48000.), 100. * lit / blocks); }
