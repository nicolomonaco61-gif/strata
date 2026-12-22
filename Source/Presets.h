#pragma once
#include "PluginProcessor.h"
// Factory presets. Movement and sound are independent: loading one never touches the other,
// except that a full preset also sets its own movement.
namespace presets {
using scintilla::Pattern;
struct Move { const char* name; bool rnd, smooth; const char* rate; float irr; Pattern pos; bool link; bool wRnd, wSmooth; const char* wRate; Pattern size; };
inline const std::vector<Move>& moves() { static const std::vector<Move> m {
    { "Salita", false, true, "1/4", 0, { -1, -.5f, 0, .5f, 1, 1, .3f, -1 }, true, false, true, "1/4", { 0 } },
    { "Discesa", false, true, "1/4", 0, { 1, .5f, 0, -.5f, -1, -1, 0, 1 }, true, false, true, "1/4", { 0 } },
    { "Ping-pong", false, true, "1/2", 0, { -1, 1 }, true, false, true, "1/2", { 0 } },
    { "Gradini", false, false, "1/8", 0, { -1, .2f, -.5f, .7f, -.2f, 1, -.8f, .4f }, true, false, false, "1/8", { 0 } },
    { "Respiro", false, true, "1 battuta", 0, { 0 }, false, false, true, "1/2", { -1, 1 } },
    { "Sciame", true, true, "1/8", .6f, { 0 }, false, true, true, "1/4", { 0 } },
    { "Glitch", true, false, "1/16", .15f, { 0 }, false, true, false, "1/32", { 0 } },
    { "Deriva", true, true, "2 battute", .8f, { 0 }, false, true, true, "1 battuta", { 0 } } }; return m; }
struct Pt { float freq, min, max, width, volt, gain, crumble, feed, blend; };
struct Sound { const char* group; const char* name; const char* move; float sub, warmth; std::vector<Pt> pts; }; // sub 0 = off
inline const std::vector<Sound>& sounds() { static const std::vector<Sound> s {
    { "Bassi", "808 caldo", "Ping-pong", 60, .8f, { { 260, 110, 1400, 1.8f, .6f, 30, .2f, .4f, 1 }, { 1100, 450, 4000, 1.2f, .5f, 30, .2f, 1, .8f } } },
    { "Bassi", "808 sbriciolato", "Ping-pong", 60, .7f, { { 260, 110, 1400, 1.8f, .6f, 30, .7f, .4f, 1 }, { 1100, 450, 4000, 1.2f, .5f, 30, .7f, 1, .9f } } },
    { "Bassi", "Reese che scava", "Salita", 60, .75f, { { 300, 120, 1800, 1.8f, .6f, 30, .4f, .4f, 1 }, { 1400, 600, 5000, 1.2f, .5f, 30, .55f, 1, .8f } } },
    { "Bassi", "Growl a gradini", "Gradini", 90, .7f, { { 500, 150, 3500, 1.0f, .7f, 32, .3f, .8f, 1 } } },
    { "Bassi", "Sub con brace", "Deriva", 110, .85f, { { 900, 300, 3000, 1.4f, .5f, 28, .6f, 1, .5f } } },
    { "Batterie", "Loop in frantumi", "Glitch", 80, .6f, { { 700, 160, 6000, 1.6f, .45f, 28, .7f, .1f, .9f } } },
    { "Batterie", "Rullante elettrico", "Gradini", 120, .55f, { { 1800, 700, 6000, 1.6f, .5f, 30, .35f, .1f, .9f } } },
    { "Batterie", "Hat che friggono", "Sciame", 200, .3f, { { 7000, 3000, 14000, 1.2f, .55f, 30, .5f, 0, .8f }, { 4000, 2000, 9000, .8f, .5f, 28, .6f, 0, .6f } } },
    { "Batterie", "Cassa sporca", "Respiro", 60, .8f, { { 220, 100, 600, 2.0f, .5f, 26, .3f, .5f, .8f } } },
    { "Batterie", "Stanza rotta", "Deriva", 70, .75f, { { 500, 160, 2500, 2.2f, .4f, 26, .65f, .2f, .7f }, { 2500, 1000, 7000, 1.4f, .4f, 26, .7f, .3f, .5f } } },
    { "Melodie", "Nastro bruciato", "Deriva", 100, .85f, { { 900, 300, 4500, 1.8f, .65f, 26, .2f, .2f, .7f } } },
    { "Melodie", "Lucciole", "Sciame", 100, .6f, { { 500, 250, 1200, .6f, .5f, 28, .5f, .2f, .8f }, { 1200, 700, 2500, .5f, .5f, 28, .5f, .2f, .8f }, { 2600, 1500, 5000, .5f, .5f, 28, .5f, .2f, .7f }, { 5200, 3000, 9000, .4f, .5f, 30, .5f, .2f, .6f }, { 9000, 6000, 14000, .4f, .5f, 30, .5f, .2f, .5f } } },
    { "Melodie", "Arpeggio spezzato", "Glitch", 100, .6f, { { 1400, 400, 6000, 1.2f, .45f, 28, .75f, .2f, .85f } } },
    { "Melodie", "Onda lenta", "Ping-pong", 100, .8f, { { 900, 250, 6000, 1.6f, .7f, 28, .15f, .3f, .8f } } },
    { "Melodie", "Polvere", "Sciame", 100, .65f, { { 3000, 1200, 9000, 1.4f, .35f, 26, .9f, .5f, .5f } } },
    { "Voci", "Megafono vivo", "Respiro", 100, .7f, { { 1300, 800, 2500, 1.6f, .65f, 26, .2f, .1f, .7f } } },
    { "Voci", "Consonanti accese", "Sciame", 150, .45f, { { 5000, 3000, 9000, 1.2f, .5f, 28, .35f, 0, .6f } } },
    { "Voci", "Radio che cede", "Glitch", 120, .75f, { { 1100, 500, 3500, 1.8f, .4f, 26, .75f, .2f, .8f } } },
    { "Voci", "Doppio in fiamme", "Deriva", 120, .8f, { { 700, 300, 1800, 1.4f, .6f, 28, .3f, .2f, .6f }, { 3200, 1800, 7000, 1.2f, .5f, 28, .5f, .2f, .5f } } },
    { "Voci", "Sussurro elettrico", "Deriva", 150, .5f, { { 4000, 2000, 10000, 1.6f, .35f, 30, .7f, .4f, .45f } } } }; return s; }
inline int rateIndex(const char* n) { for (int i = 0; i < kNumRates; ++i) if (juce::String(kRates[i].name) == n) return i; jassertfalse; return 8; }
inline bool still(const Pattern& q) { for (int k = 0; k < q.n; ++k) if (q.v[(size_t) k] != 0) return false; return true; }
inline void apply(BriciolaProcessor& p, const Move& m) { // linked movements give the width the same motion as the position
    for (int i = 0; i < 5; ++i) for (int k = 0; k < 2; ++k) { const bool own = k == 1 && ! m.link; const juce::String a = k ? "size" : "pos"; auto s = [&](const char* id, float v) { p.set(ids::p(i, (a + id).toRawUTF8()), v); };
        const auto& pat = own ? m.size : m.pos; const bool rnd = own ? m.wRnd : m.rnd; s("Hold", ! rnd && still(pat)); s("Rnd", rnd); s("Smooth", own ? m.wSmooth : m.smooth); s("Rate", (float) rateIndex(own ? m.wRate : m.rate)); s("Irr", m.irr);
        Pattern q = still(pat) ? Pattern { -1, 1 } : pat; const Pattern from = q; for (int n = 0; n < q.n; ++n) q.v[(size_t) n] = from.v[(size_t) ((n + i) % from.n)]; p.setPattern(i, k, q); } } // each further point starts a little later
inline void apply(BriciolaProcessor& p, const Sound& s) {
    for (auto* q : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q)) r->setValueNotifyingHost(r->getDefaultValue());
    for (int i = 0; i < 5; ++i) { const bool on = i < (int) s.pts.size(); p.set(ids::p(i, "on"), on); if (! on) continue; const auto& t = s.pts[(size_t) i]; auto w = [&](const char* id, float v) { p.set(ids::p(i, id), v); };
        const float c = std::sqrt(t.min * t.max); w("freq", c); w("lean", std::log(t.freq / c) / std::log(t.max / c)); w("travel", std::log2(t.max / t.min) / 2); const float lo = juce::jmax(1 / 6.f, t.width / 2.5f), hi = juce::jmin(3.f, t.width * 1.7f); const float wc = std::sqrt(lo * hi); w("width", wc); w("wlean", std::log(t.width / wc) / std::log(hi / wc)); w("wvar", std::log2(hi / lo) / 2); w("voltage", t.volt); w("gain", t.gain); w("crumble", t.crumble); w("feed", t.feed); w("blend", t.blend); }
    p.set("subOn", s.sub > 0); if (s.sub > 0) p.set("subFreq", s.sub); p.set("warmth", s.warmth);
    for (auto& m : moves()) if (juce::String(m.name) == s.move) apply(p, m);
    p.presetName = s.name; }
// A fresh drawn pattern for one point: kind 0 = where it goes, 1 = how wide it is.
inline void randomise(BriciolaProcessor& p, int i, int kind, juce::Random& r) {
    const juce::String a = kind ? "size" : "pos"; auto s = [&](const char* id, float v) { p.set(ids::p(i, (a + id).toRawUTF8()), v); }; auto pick = [&](std::initializer_list<const char*> l) { return (float) rateIndex(l.begin()[r.nextInt((int) l.size())]); };
    const int cells[] { 4, 4, 8, 8, 8, 16 }; Pattern q; q.n = cells[r.nextInt(6)]; const int motif = q.n > 4 && r.nextBool() ? q.n / 2 : q.n, style = r.nextInt(3); float x = r.nextFloat() * 2 - 1;
    for (int k = 0; k < q.n; ++k) { if (k < motif) x = style == 0 ? r.nextFloat() * 2 - 1 : style == 1 ? juce::jlimit(-1.f, 1.f, x + (r.nextFloat() - .5f) * 1.6f) : (k % 2 ? 1.f : -1.f) * (.3f + .7f * r.nextFloat()); q.v[(size_t) k] = k < motif ? x : r.nextInt(4) == 0 ? r.nextFloat() * 2 - 1 : q.v[(size_t) (k - motif)]; }
    float lo = 1, hi = -1; for (int k = 0; k < q.n; ++k) { lo = juce::jmin(lo, q.v[(size_t) k]); hi = juce::jmax(hi, q.v[(size_t) k]); }
    if (hi - lo < 1.2f) for (int k = 0; k < q.n; ++k) q.v[(size_t) k] = hi - lo < .01f ? (k % 2 ? .8f : -.8f) : juce::jmap(q.v[(size_t) k], lo, hi, -.8f, .8f); // always travels
    const bool smooth = r.nextBool(); s("Hold", 0); s("Rnd", 0); s("Smooth", smooth); s("Rate", smooth ? pick({ "1/8", "1/4", "1/4", "1/2" }) : pick({ "1/16", "1/8", "1/8", "1/8.", "1/4" })); p.setPattern(i, kind, q);
    const auto reach = ids::p(i, kind ? "wvar" : "travel"); if (p.value(reach) < .5f) p.set(reach, 1.2f); }
inline juce::File folder(bool movement) {
    auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile("Audio/Presets");
   #endif
    return base.getChildFile("Briciola").getChildFile(movement ? "Movimento" : "Suoni"); }
inline bool isMovement(const juce::String& id) { return id.contains("_pos") || id.contains("_size") || id.endsWith("_travel") || id.endsWith("_wvar") || id.endsWith("lean"); }
inline bool save(BriciolaProcessor& p, const juce::String& name, bool movement) {
    const auto clean = juce::File::createLegalFileName(name.trim()); if (clean.isEmpty()) return false;
    if (! movement) p.presetName = clean; auto f = folder(movement).getChildFile(clean + ".briciola"); if (! f.getParentDirectory().createDirectory()) return false;
    auto x = p.fullState().createXml(); return x != nullptr && x->writeTo(f); }
inline bool load(BriciolaProcessor& p, const juce::File& f, bool movement) {
    auto x = juce::parseXML(f); if (x == nullptr) return false; auto t = juce::ValueTree::fromXml(*x); if (! t.hasType(p.apvts.state.getType())) return false;
    if (movement) { auto now = p.fullState(); for (int i = now.getNumChildren(); --i >= 0;) { auto c = now.getChild(i); if (c.hasType("PATTERN")) { now.removeChild(i, nullptr); continue; } if (isMovement(c["id"].toString())) { auto s = t.getChildWithProperty("id", c["id"]); if (s.isValid()) c.setProperty("value", s["value"], nullptr); } }
        for (const auto& c : t) if (c.hasType("PATTERN")) now.appendChild(c.createCopy(), nullptr); t = now; }
    else t.setProperty("preset", f.getFileNameWithoutExtension(), nullptr);
    p.applyState(t); return true; }
}
