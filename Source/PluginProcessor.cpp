#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;
BriciolaProcessor::BriciolaProcessor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo()).withOutput("Output", AudioChannelSet::stereo())), apvts(*this, nullptr, "BRICIOLA", makeLayout()) {
    auto g = [&](const String& id) { auto* p = apvts.getRawParameterValue(id); jassert(p); return p; };
    for (int i = 0; i < 5; ++i) { auto q = [&](const char* s) { return g(ids::p(i, s)); };
        raw[i] = { q("on"), q("freq"), q("travel"), q("width"), q("wvar"), q("lean"), q("wlean"), q("voltage"), q("gain"), q("crumble"), q("feed"), q("blend"), q("contain"), { q("posHold"), q("sizeHold") },
                   { q("posRnd"), q("sizeRnd") }, { q("posSmooth"), q("sizeSmooth") }, { q("posRate"), q("sizeRate") }, { q("posIrr"), q("sizeIrr") } };
        static const scintilla::Pattern start[5] { { -1, 1 }, { .8f, -.8f, .3f, -.4f }, { 0, 1, -1, .4f }, { -1, -.2f, .5f, 1 }, { 1, -.6f, .2f, -1 } }; setPattern(i, 0, start[i]); setPattern(i, 1, { -1, 1 }); }
    subOn = g("subOn"); subFreq = g("subFreq"); input = g("input"); low = g("low"); high = g("high"); warmth = g("warmth"); mix = g("mix"); output = g("output"); shift = g("shift"); wscale = g("wscale"); amount = g("amount"); repeat = g("repeat"); seedParam = g("seed");
}
bool BriciolaProcessor::isBusesLayoutSupported(const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return o == l.getMainInputChannelSet() && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo()); }
void BriciolaProcessor::set(const String& id, float v) { if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v)); }
scintilla::Pattern BriciolaProcessor::pattern(int i, int k) const { scintilla::Pattern p; p.n = jlimit(1, 32, slots[i][k].n.load()); for (int s = 0; s < 32; ++s) p.v[(size_t) s] = slots[i][k].v[(size_t) s].load(std::memory_order_relaxed); return p; }
void BriciolaProcessor::setPattern(int i, int k, const scintilla::Pattern& p) { for (int s = 0; s < 32; ++s) slots[i][k].v[(size_t) s].store(jlimit(-1.f, 1.f, p.v[(size_t) s]), std::memory_order_relaxed); slots[i][k].n.store(jlimit(1, 32, p.n)); }
scintilla::Motion BriciolaProcessor::motion(int i, int k) const { scintilla::Motion m; const auto& r = raw[i]; m.hold = *r.hold[k] > 0.5f; m.random = *r.rnd[k] > 0.5f; m.smooth = *r.smooth[k] > 0.5f; m.stepBeats = kRates[jlimit(0, kNumRates - 1, (int) r.rate[k]->load())].beats; m.irregularity = *r.irr[k]; m.pattern = pattern(i, k); return m; }
scintilla::PointParams BriciolaProcessor::point(int i) const {
    scintilla::PointParams p; const auto& r = raw[i]; const float t = std::exp2(r.travel->load()), v = std::exp2(r.wvar->load());
    p.on = *r.on > 0.5f; p.freq = *r.freq; p.minFreq = std::max(20.f, p.freq / t); p.maxFreq = std::min(20000.f, p.freq * t); p.width = *r.width; p.minWidth = std::max(1 / 6.f, p.width / v); p.maxWidth = std::min(3.f, p.width * v);
    p.voltage = *r.voltage; p.gainDb = *r.gain; p.crumble = *r.crumble; p.feed = *r.feed; p.blend = *r.blend; p.contain = *r.contain; p.link = false; p.position = motion(i, 0); p.size = motion(i, 1); if (held >> i & 1) p.position.hold = p.size.hold = true;
    if (! p.position.hold) p.freq *= std::pow(t, r.lean->load()); if (! p.size.hold) p.width *= std::pow(v, r.wlean->load()); return p; }
scintilla::Engine::Place BriciolaProcessor::place(int i, double at) const { scintilla::Params g; g.shiftOct = *shift; g.widthScale = *wscale; g.motionAmount = *amount; g.seed = liveSeed; return scintilla::Engine::place(point(i), g, at, i); }
void BriciolaProcessor::pull() {
    auto& q = engine.params; for (int i = 0; i < 5; ++i) q.points[(size_t) i] = point(i);
    q.subClean = *subOn > 0.5f; q.subFreq = *subFreq; q.inputDb = *input; q.lowDb = *low; q.highDb = *high; q.warmth = *warmth; q.mix = *mix; q.outputDb = *output; q.shiftOct = *shift; q.widthScale = *wscale; q.motionAmount = *amount;
    q.seed = *repeat > 0.5f ? (uint32_t) seedParam->load() : fresh; liveSeed = q.seed;
}
void BriciolaProcessor::prepareToPlay(double sr, int block) { pull(); engine.prepare(sr); spare.assign((size_t) jmax(1, block), 0.f); setLatencySamples(scintilla::Engine::kLatency); }
void BriciolaProcessor::processBlock(AudioBuffer<float>& b, MidiBuffer&) {
    ScopedNoDenormals nd; const int n = b.getNumSamples(); if (n == 0 || b.getNumChannels() == 0) return;
    double bpm = 120; bool playing = false; double at = beats;
    if (auto* h = getPlayHead()) if (auto pos = h->getPosition()) { if (auto t = pos->getBpm()) bpm = jlimit(10.0, 999.0, *t); playing = pos->getIsPlaying(); if (playing) if (auto q = pos->getPpqPosition()) at = *q; }
    if (playing && ! wasPlaying) fresh = fresh * 1664525u + 1013904223u; wasPlaying = playing;
    pull();
    // hosts may send blocks longer than announced: work in chunks of the spare channel
    for (int from = 0; from < n; from += (int) spare.size()) { const int len = jmin(n - from, (int) spare.size()); float* L = b.getWritePointer(0, from); float* R = spare.data();
        if (b.getNumChannels() > 1) R = b.getWritePointer(1, from); else std::copy(L, L + len, R);
        engine.process(L, R, len, at + from * bpm / 60 / getSampleRate(), bpm); }
    beats = at + n * bpm / 60 / getSampleRate(); liveBeats = beats; liveBpm = bpm; ++blocks;
    for (size_t i = 0; i < 5; ++i) { liveFreq[i] = engine.liveFreq[i]; liveWidth[i] = engine.liveWidth[i]; liveArc[i] = engine.liveArc[i]; }
    int w = scopePos.load(); for (int s = 0; s < n; ++s) { scope[(size_t) w].store(b.getSample(0, s), std::memory_order_relaxed); w = (w + 1) & (kScope - 1); } scopePos = w;
}
ValueTree BriciolaProcessor::fullState() {
    auto t = apvts.copyState(); while (t.getChildWithName("PATTERN").isValid()) t.removeChild(t.getChildWithName("PATTERN"), nullptr);
    for (int i = 0; i < 5; ++i) for (int k = 0; k < 2; ++k) { const auto p = pattern(i, k); StringArray a; for (int s = 0; s < p.n; ++s) a.add(String(p.v[(size_t) s], 3)); ValueTree c("PATTERN"); c.setProperty("point", i, nullptr); c.setProperty("kind", k, nullptr); c.setProperty("steps", a.joinIntoString(" "), nullptr); t.appendChild(c, nullptr); }
    t.setProperty("preset", presetName, nullptr); return t; }
void BriciolaProcessor::applyState(const ValueTree& t) {
    if (! t.hasType(apvts.state.getType())) return;
    for (const auto& c : t) if (c.hasType("PATTERN")) { const int i = c["point"], k = c["kind"]; if (! isPositiveAndBelow(i, 5) || ! isPositiveAndBelow(k, 2)) continue; scintilla::Pattern p; for (auto& s : StringArray::fromTokens(c["steps"].toString(), false)) if (p.n < 32) p.v[(size_t) p.n++] = s.getFloatValue(); if (p.n > 0) setPattern(i, k, p); }
    presetName = t.getProperty("preset", "Iniziale").toString();
    auto clean = t.createCopy(); while (clean.getChildWithName("PATTERN").isValid()) clean.removeChild(clean.getChildWithName("PATTERN"), nullptr); apvts.replaceState(clean); }
void BriciolaProcessor::getStateInformation(MemoryBlock& m) { if (auto x = fullState().createXml()) copyXmlToBinary(*x, m); }
void BriciolaProcessor::setStateInformation(const void* d, int n) { if (auto x = getXmlFromBinary(d, n)) applyState(ValueTree::fromXml(*x)); }
AudioProcessorEditor* BriciolaProcessor::createEditor() { return new BriciolaEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BriciolaProcessor(); }
