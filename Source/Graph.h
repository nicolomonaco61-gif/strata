#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Look.h"
// The spectrum as a halftone field. Points are smears of light that leave trails; lit arcs draw filaments.
class Graph : public juce::Component, private juce::Timer {
public:
    std::function<void(int)> onSelect; int selected = 0;
    explicit Graph(BriciolaProcessor& p) : proc(p), fft(12), window(4096, juce::dsp::WindowingFunction<float>::hann) {
        juce::Random r(7); std::array<float, 32 * 32> c; for (auto& v : c) v = r.nextFloat();
        for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) { const int X = x / 8, Y = y / 8; auto s = [](float t) { return t * t * (3 - 2 * t); }; const float u = s((x % 8) / 8.f), v = s((y % 8) / 8.f); auto at = [&](int a, int b) { return c[(size_t) ((b & 31) * 32 + (a & 31))]; };
            noise[(size_t) (y * 256 + x)] = juce::jmap(v, juce::jmap(u, at(X, Y), at(X + 1, Y)), juce::jmap(u, at(X, Y + 1), at(X + 1, Y + 1))); }
        for (auto& g : grain) g = (int8_t) (r.nextInt(17) - 8); setTitle("Spettro e punti"); startTimerHz(30); }
    void advance() { timerCallback(); }
    const juce::Image& picture() const { return image; }
    void resized() override { W = juce::jmax(8, getWidth()); H = juce::jmax(8, getHeight()); w4 = W / 4 + 2; h4 = H / 4 + 2; field.assign((size_t) (w4 * h4), 0.f); next = field; image = juce::Image(juce::Image::ARGB, W, H, true); }
    void paint(juce::Graphics& g) override {
        g.drawImageAt(image, 0, 0); g.setFont(look::font(14));
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f }) { const float x = xOf(f); g.setColour(look::light.withAlpha(.35f)); g.fillRect(x, (float) H - 6, 1.f, 6.f); g.setColour(look::light.withAlpha(.75f)); g.drawText(f < 1000 ? juce::String((int) f) : juce::String((int) (f / 1000)) + "k", juce::Rectangle<float>(x - 20, (float) H - 24, 40, 16), juce::Justification::centred); }
        if (proc.value("subOn") > .5f) { const float x = xOf(proc.value("subFreq")); g.setColour(look::light.withAlpha(.6f)); for (float y = 0; y < (float) H - 28; y += 7) g.fillRect(x, y, 1.f, 3.f); g.drawText("Sub pulito", juce::Rectangle<float>(juce::jmax(6.f, x - 78), 8, 72, 16), x > 84 ? juce::Justification::centredRight : juce::Justification::centredLeft); }
        for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < 5; ++i) if (on(i) && (i == selected || proc.isChosen(i)) == (pass == 1)) { const bool sel = pass == 1; const auto c = dot(i);
            if (sel) { const auto p = proc.point(i); const float hw = reach(i), y = (float) H - 31; if (i == selected) { g.setColour(look::light.withAlpha(.5f)); if (! p.position.hold) g.fillRoundedRectangle(xOf(p.minFreq), y, xOf(p.maxFreq) - xOf(p.minFreq), 3, 1.5f); g.setColour(look::light); g.fillEllipse(c.x - 4, y - 2.5f, 8, 8); } // the road it travels
                g.setColour(look::light); g.fillRect(c.x - hw, c.y - 1, hw * 2, 2.f); for (float x : { c.x - hw, c.x + hw }) g.fillRoundedRectangle(x - 3, c.y - 13, 6, 26, 3); } // the frequencies it takes
            const float r = sel ? 17.f : 14.f; g.setColour(sel ? look::light : look::ink); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r); g.setColour(look::light); g.drawEllipse(c.x - r, c.y - r, 2 * r, 2 * r, 2); g.setColour(sel ? look::ink : look::light); g.setFont(look::font(sel ? 21.f : 18.f)); g.drawText(juce::String(rank(i)), juce::Rectangle<float>(c.x - r, c.y - r, 2 * r, 2 * r), juce::Justification::centred); }
        g.setFont(look::font(15)); g.setColour(look::light);
        if (proc.count() == 0) { g.setFont(look::font(20)); g.drawText("Premi Aggiungi per accendere un pallino", getLocalBounds(), juce::Justification::centred); }
        else if (on(selected)) { const auto q = proc.place(selected, proc.viewBeats); if ((proc.chosen & (proc.chosen - 1)) != 0) g.drawText(proc.chosenNames(selected) + " insieme", getLocalBounds().reduced(14, 9), juce::Justification::topRight); else g.drawText("Pallino " + juce::String(rank(selected)) + "   " + text("freq", (float) q.freq) + "   largo " + text("width", (float) q.width), getLocalBounds().reduced(14, 9), juce::Justification::topRight); } }
    int rank(int i) const { int n = 0; for (int k = 0; k <= i; ++k) n += on(k); return n; }
    juce::Point<float> dot(int i) const { return { xOf((float) proc.place(i, proc.viewBeats).freq), yOf(val(i, "blend")) }; } // where it is right now
    bool add(float f = 0, float blend = -1) { for (int i = 0; i < 5; ++i) if (! on(i)) { if (f > 0) proc.set(ids::p(i, "freq"), f); if (blend >= 0) proc.set(ids::p(i, "blend"), juce::jmax(.1f, blend)); click(ids::p(i, "on"), 1); choose(i); return true; } return false; }
    void remove(int i) { if (! on(i)) return; click(ids::p(i, "on"), 0); for (int d = 1; d < 5; ++d) for (int k : { i - d, i + d }) if (k >= 0 && k < 5 && on(k)) { choose(k); return; } choose(i); }
    int edge(juce::Point<float> p) const { int best = -1; float d = 10; for (int i = 0; i < 5; ++i) if (on(i) && (i == selected || proc.isChosen(i))) { const auto c = dot(i); const float q = std::abs(std::abs(p.x - c.x) - reach(i)) - (i == selected ? 1.f : 0.f); if (std::abs(p.y - c.y) < 18 && q < d) { d = q; best = i; } } return best; }
    // one dot, or several with Cmd
    void choose(int i, bool add = false) { if (! add) proc.chosen = 1u << i; else if (! proc.isChosen(i)) proc.chosen |= 1u << i; else if ((proc.chosen & (proc.chosen - 1)) != 0) { proc.chosen &= ~(1u << i); if (i == selected) for (int k = 0; k < 5; ++k) if (proc.isChosen(k)) { i = k; break; } if (! proc.isChosen(i)) i = selected; }
        selected = i; if (onSelect) onSelect(i); }
    void chooseAll() { proc.chosen = 0; for (int i = 0; i < 5; ++i) if (on(i)) proc.chosen |= 1u << i; if (onSelect) onSelect(selected); }
    void mouseDown(const juce::MouseEvent& e) override {
        drag = None; which = -1; const auto p = e.position; which = hit(p); if (which < 0) which = edge(p);
        if (which >= 0 && e.mods.isCommandDown()) { choose(which, true); which = -1; return; }
        if (which >= 0) { drag = hit(p) >= 0 ? Move : Width; if (proc.isChosen(which)) { selected = which; if (onSelect) onSelect(which); } else choose(which); } // a dot of the group carries the group
        moving = false; if (which >= 0) grab = p - dot(which); }
    void mouseDrag(const juce::MouseEvent& e) override { if (which < 0) return;
        if (! moving) { if (e.getDistanceFromDragStart() < 3) return; moving = true; anchor = dot(which); uint32_t h = 0; proc.eachChosen(which, [&](int i) { from[(size_t) i] = { (float) proc.place(i, proc.viewBeats).freq, val(i, "blend") }; for (auto* n : drag == Move ? std::initializer_list<const char*> { "freq", "blend" } : std::initializer_list<const char*> { "width" }) par(i, n)->beginChangeGesture(); proc.set(ids::p(i, "freq"), from[(size_t) i].x); h |= 1u << i; }); proc.held = h; } // picked up: it stops and follows the hand
        if (drag == Move) { const float ratio = fOf(e.position.x - grab.x) / from[(size_t) which].x, lift = blendOf(e.position.y - grab.y) - from[(size_t) which].y; proc.eachChosen(which, [&](int i) { proc.set(ids::p(i, "freq"), juce::jlimit(20.f, 20000.f, from[(size_t) i].x * ratio)); proc.set(ids::p(i, "blend"), juce::jlimit(0.f, 1.f, from[(size_t) i].y + lift)); }); }
        else { const float w = juce::jlimit(1 / 6.f, 3.f, 2 * std::abs(e.position.x - anchor.x) / octave()); proc.eachChosen(which, [&](int i) { proc.set(ids::p(i, "width"), w); }); } }
    void mouseUp(const juce::MouseEvent&) override { if (moving) proc.eachChosen(which, [&](int i) { for (auto* n : drag == Move ? std::initializer_list<const char*> { "freq", "blend" } : std::initializer_list<const char*> { "width" }) par(i, n)->endChangeGesture(); }); proc.held = 0; moving = false; drag = None; which = -1; }
    void mouseDoubleClick(const juce::MouseEvent& e) override { mouseUp(e); if (e.mods.isCommandDown()) return; const int h = hit(e.position); if (h >= 0) remove(h); else add(juce::jlimit(20.f, 20000.f, fOf(e.position.x)), juce::jlimit(0.f, 1.f, blendOf(e.position.y))); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override { int i = hit(e.position); if (i < 0) i = selected; if (! on(i)) return; const float w = juce::jlimit(1 / 6.f, 3.f, val(i, "width") * std::pow(2.f, d.deltaY * (d.isReversed ? -1.f : 1.f))); proc.eachChosen(i, [&](int k) { click(ids::p(k, "width"), w); }); }
    void mouseMove(const juce::MouseEvent& e) override { setMouseCursor(hit(e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : edge(e.position) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
private:
    enum Drag { None, Move, Width }; Drag drag = None; int which = -1; bool moving = false; juce::Point<float> grab, anchor; std::array<juce::Point<float>, 5> from; uint32_t seen = 0; int quiet = 0;
    float val(int i, const char* n) const { return proc.value(ids::p(i, n)); } bool on(int i) const { return val(i, "on") > .5f; }
    juce::String text(const char* n, float v) const { auto* p = proc.apvts.getParameter(ids::p(0, n)); return p->getText(p->convertTo0to1(v), 24); }
    float octave() const { return (float) W / std::log2(1000.f); } float xOf(float f) const { return (float) W * std::log(juce::jmax(f, 20.f) / 20) / std::log(1000.f); } float fOf(float x) const { return 20 * std::pow(1000.f, x / (float) W); }
    float yOf(float b) const { return juce::jmap(b, (float) H - 70, 44.f); } float blendOf(float y) const { return juce::jmap(y, (float) H - 70, 44.f, 0.f, 1.f); } float reach(int i) const { return juce::jmax(24.f, (float) proc.place(i, proc.viewBeats).width * octave() / 2); }
    int hit(juce::Point<float> p) const { int best = -1; float d = 26; for (int i = 0; i < 5; ++i) if (on(i)) { const float q = dot(i).getDistanceFrom(p) - (i == selected ? 2.f : 0.f); if (q < d) { d = q; best = i; } } return best; }
    juce::RangedAudioParameter* par(int i, const char* n) { return proc.apvts.getParameter(ids::p(i, n)); }
    void click(const juce::String& id, float v) { auto* p = proc.apvts.getParameter(id); p->beginChangeGesture(); proc.set(id, v); p->endChangeGesture(); }
    float nz(float x, float y) const { const float fx = std::floor(x), fy = std::floor(y); const int X = (int) fx, Y = (int) fy; const float u = x - fx, v = y - fy; auto at = [&](int a, int b) { return noise[(size_t) ((b & 255) * 256 + (a & 255))]; }; return juce::jmap(v, juce::jmap(u, at(X, Y), at(X + 1, Y)), juce::jmap(u, at(X, Y + 1), at(X + 1, Y + 1))); }
    void splat(float x, float y, float a) { x /= 4; y /= 4; const int X = (int) x, Y = (int) y; for (int j = -1; j <= 2; ++j) for (int i = -1; i <= 2; ++i) { const int p = X + i, q = Y + j; if (p < 0 || q < 0 || p >= w4 || q >= h4) continue; const float dx = x - (float) p, dy = y - (float) q; next[(size_t) (q * w4 + p)] += a * std::exp(-(dx * dx + dy * dy) * 1.3f); } }
    void timerCallback() override {
        if (field.empty()) return; t += 1 / 30.f;
        const uint32_t b = proc.blocks; if (b != seen) { quiet = 0; proc.viewBeats = proc.liveBeats; } else if (++quiet > 4) proc.viewBeats += proc.liveBpm / 60 / 30; seen = b; // no audio from the host: keep moving
        int r = proc.scopePos.load() - 4096; std::array<float, 8192> d {}; for (int i = 0; i < 4096; ++i) d[(size_t) i] = proc.scope[(size_t) ((r + i) & (BriciolaProcessor::kScope - 1))].load(std::memory_order_relaxed);
        window.multiplyWithWindowingTable(d.data(), 4096); fft.performFrequencyOnlyForwardTransform(d.data(), true); const float sr = proc.getSampleRate() > 0 ? (float) proc.getSampleRate() : 48000.f;
        level.resize((size_t) w4); for (int x = 0; x < w4; ++x) { const float a = fOf((float) x * 4 - 4) * 4096 / sr, b = fOf((float) x * 4 + 4) * 4096 / sr; float m = 0; if (b - a < 1.5f) { const float c = juce::jlimit(1.f, 2046.f, (a + b) / 2); const int k = (int) c; m = juce::jmap(c - (float) k, d[(size_t) k], d[(size_t) k + 1]); } else for (int k = (int) a; k <= juce::jmin(2047, (int) b); ++k) m = juce::jmax(m, d[(size_t) k]);
            const float dB = juce::Decibels::gainToDecibels(m / 1024, -120.f) + 3 * std::log2(juce::jmax(1.f, fOf((float) x * 4) / 100)); const float v = juce::jlimit(0.f, 1.f, (dB + 78) / 84); auto& l = level[(size_t) x]; l += (v - l) * (v > l ? .6f : .16f); }
        for (int y = 0; y < h4; ++y) { const float ny = 1 - (float) y / (float) h4; for (int x = 0; x < w4; ++x) { // veils hanging over the spectrum curve
            const float over = level[(size_t) x] * .92f - ny; float v = 0; if (over > -.12f) { const float n = nz((float) x * .22f + 9 * nz((float) x * .05f, (float) y * .06f + t * .5f), (float) y * .05f - t * .9f); v = juce::jlimit(0.f, 1.f, (over + .12f) * 5) * (.16f + .62f * n * n); } next[(size_t) (y * w4 + x)] = v; } }
        for (int i = 0; i < 5; ++i) if (on(i)) { const auto at = proc.place(i, proc.viewBeats); const float f = (float) at.freq, wd = (float) at.width, arc = quiet > 4 ? 0.f : proc.liveArc[(size_t) i].load(); const float cx = xOf(f) / 4, cy = yOf(val(i, "blend")) / 4, hw = juce::jmax(5.f, wd * octave() / 8), hh = 15 + 9 * arc;
            for (int y = 0; y < h4; ++y) for (int x = juce::jmax(0, (int) (cx - hw * 2.6f)); x < juce::jmin(w4, (int) (cx + hw * 2.6f)); ++x) { const float n = nz((float) x * .16f + (float) i * 31, (float) y * .16f - t * 2) - .5f, m = nz((float) x * .13f - t * 1.7f, (float) y * .13f + (float) i * 17) - .5f; const float dx = ((float) x - cx + n * hw * .9f) / hw, dy = ((float) y - cy + m * 26) / hh, q = dx * dx + dy * dy; if (q < 6) next[(size_t) (y * w4 + x)] += (.34f + .5f * arc) * juce::jmin(1.f, .55f + hw / 60) * std::exp(-q * 1.5f); }
            if (arc > .04f) for (int s = 0; s < 4; ++s) { const float ph = (float) (i * 7 + s * 13); for (float u = -1; u <= 1; u += .012f) { const float e = 1 - u * u, y = cy * 4 + e * 95 * (nz(u * 5 + ph + t * 3, ph + t * 5) - .5f) * (1.2f + arc) + e * 16 * (nz(u * 42 + ph, t * 60 + ph) - .5f); splat(cx * 4 + u * hw * 5.2f, y, (.25f + .75f * arc) * e * .5f * juce::jmin(1.f, .25f + hw / 40)); } } }
        for (size_t k = 0; k < field.size(); ++k) field[k] = juce::jmax(next[k], field[k] * .84f);
        juce::Image::BitmapData px(image, juce::Image::BitmapData::writeOnly); const int go = juce::Random::getSystemRandom().nextInt(4096);
        for (int y = 0; y < H; ++y) { const float fy = (float) y / 4; const int Y = (int) fy; const float v = fy - (float) Y; auto* o = px.getLinePointer(y); const float* a = &field[(size_t) (Y * w4)]; const float* b = a + w4;
            for (int x = 0; x < W; ++x, o += px.pixelStride) { const int X = x >> 2; const float u = (float) (x & 3) * .25f; float c = (a[X] + (a[X + 1] - a[X]) * u) * (1 - v) + (b[X] + (b[X + 1] - b[X]) * u) * v; c = c / (1 + .45f * c);
                static const auto dots = [] { std::array<float, 36> s {}; for (int j = 0; j < 6; ++j) for (int k = 0; k < 6; ++k) s[(size_t) (j * 6 + k)] = .5f + .25f * (std::cos((float) (j + k) * 1.0471976f) + std::cos((float) (j - k) * 1.0471976f)); return s; }();
                const float cover = juce::jlimit(0.f, 1.f, (c * 1.55f - .12f - dots[(size_t) ((y % 6) * 6 + x % 6)] * .8f) * 3 + .35f) * juce::jmin(1.f, c * 6), hot = juce::jlimit(0.f, 1.f, (c - .52f) * 2.6f); const int gr = grain[(size_t) ((x * 7 + y * 131 + go) & 4095)];
                auto mix = [&](float dark, float glow, float sky, float white) { const float ground = dark + (glow - dark) * juce::jmin(1.f, c * .75f), dot = sky + (white - sky) * hot; return (juce::uint8) juce::jlimit(0, 255, (int) (ground + (dot - ground) * cover) + gr); };
                reinterpret_cast<juce::PixelARGB*>(o)->setARGB(255, mix(30, 66, 116, 246), mix(30, 98, 170, 249), mix(34, 142, 240, 252)); } }
        repaint(); }
    BriciolaProcessor& proc; juce::dsp::FFT fft; juce::dsp::WindowingFunction<float> window; std::array<float, 65536> noise {}; std::array<int8_t, 4096> grain {}; std::vector<float> field, next, level; juce::Image image; int W = 8, H = 8, w4 = 4, h4 = 4; float t = 0;
};
// Steps you draw by hand. In random mode it shows the sequence that is coming.
class Steps : public juce::Component, private juce::Timer {
public:
    Steps(BriciolaProcessor& p, int k) : proc(p), kind(k) { startTimerHz(30); setTitle(k ? "Pattern della larghezza" : "Pattern della posizione"); }
    void show(int p) { point = p; repaint(); }
    void length(int n) { proc.eachChosen(point, [&](int d) { auto p = proc.pattern(d, kind); for (int i = p.n; i < n; ++i) p.v[(size_t) i] = p.v[(size_t) (i % p.n)]; p.n = n; proc.setPattern(d, kind, p); }); mouseUpNotify(); repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); } void mouseUp(const juce::MouseEvent&) override { mouseUpNotify(); }
    void mouseDrag(const juce::MouseEvent& e) override { const auto m = proc.motion(point, kind); if (m.random || m.hold) return; auto p = m.pattern; const int s = juce::jlimit(0, p.n - 1, (int) (e.position.x * (float) p.n / (float) getWidth())); float v = juce::jlimit(-1.f, 1.f, 1 - 2 * (e.position.y - 6) / ((float) getHeight() - 12)); if (std::abs(v) < .06f) v = 0; proc.eachChosen(point, [&](int i) { auto q = proc.pattern(i, kind); if (i == point || q.n == p.n) { q.v[(size_t) s] = v; proc.setPattern(i, kind, q); } }); repaint(); }
    void paint(juce::Graphics& g) override {
        const auto m = proc.motion(point, kind); const float W = (float) getWidth(), H = (float) getHeight(); g.setColour(look::ink); g.fillRoundedRectangle(getLocalBounds().toFloat(), 8); g.setFont(look::font(16));
        if (m.hold) { g.setColour(look::light.withAlpha(.7f)); g.drawText(kind ? "Larghezza fissa" : "Il pallino resta dove lo metti", getLocalBounds(), juce::Justification::centred); return; }
        const int n = m.random ? 16 : m.pattern.n; const double span = n * m.stepBeats, now = proc.viewBeats, base = std::floor(now / span) * span; auto y = [H](float v) { return 6 + (1 - v) / 2 * (H - 12); };
        g.setColour(look::light.withAlpha(.16f)); for (int i = 1; i < n; ++i) g.fillRect(W * (float) i / (float) n, 6.f, 1.f, H - 12);
        if (! m.random) { g.setColour(look::sky.withAlpha(.4f)); for (int i = 0; i < n; ++i) { const float a = y(m.pattern.v[(size_t) i]), w = W / (float) n; g.fillRect(w * (float) i + 1, juce::jmin(a, H / 2), w - 1, juce::jmax(2.f, std::abs(a - H / 2))); } }
        juce::Path c; const int stream = point * 2 + kind; for (int x = 0; x <= (int) W; ++x) { const float v = y(scintilla::moveValue(m, base + span * x / W, proc.seed(), stream)); if (x == 0) c.startNewSubPath(0, v); else c.lineTo((float) x, v); } g.setColour(look::light); g.strokePath(c, juce::PathStrokeType(2, juce::PathStrokeType::curved));
        const float x = W * (float) ((now - base) / span), v = y(scintilla::moveValue(m, now, proc.seed(), stream)); g.setColour(look::sky); g.fillEllipse(x - 6, v - 6, 12, 12); g.setColour(look::light); g.drawEllipse(x - 6, v - 6, 12, 12, 1.5f); }
private: void timerCallback() override { repaint(); } void mouseUpNotify() { proc.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); } BriciolaProcessor& proc; int point = 0; const int kind; };
