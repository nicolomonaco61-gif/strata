#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

StrataProcessor::StrataProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                      .withOutput("Output", AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STRATA", createLayout())
{
    auto g = [this](const String& id) { return apvts.getRawParameterValue(id); };
    p.quality = g(ids::quality); p.cycle = g(ids::cycle);
    for (int i = 0; i < 4; ++i) p.x[i] = g(ids::xover(i));
    for (int b = 0; b < 5; ++b)
    {
        p.mode[b] = g(ids::band(b, "mode"));       p.speed[b] = g(ids::band(b, "speed"));
        p.offset[b] = g(ids::band(b, "offset"));   p.pattern[b] = g(ids::band(b, "pattern"));
        p.stutter[b] = g(ids::band(b, "stutter")); p.scrRate[b] = g(ids::band(b, "scrRate"));
        p.scrDepth[b] = g(ids::band(b, "scrDepth")); p.gain[b] = g(ids::band(b, "gain"));
        p.mute[b] = g(ids::band(b, "mute"));       p.solo[b] = g(ids::band(b, "solo"));
    }
    p.gT = g(ids::gT); p.gN = g(ids::gN); p.gX = g(ids::gX); p.transDry = g(ids::transDry);
    p.mix = g(ids::mix); p.out = g(ids::out);
    apvts.addParameterListener(ids::quality, this);
    for (auto& s : spectrum) s.store(-120.f);
}

StrataProcessor::~StrataProcessor()
{
    apvts.removeParameterListener(ids::quality, this);
    cancelPendingUpdate();
}

bool StrataProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

static int fftSizeForQuality(int q) { return q == 0 ? 1024 : (q == 1 ? 2048 : 4096); }

void StrataProcessor::rebuildEngines()
{
    const int n = fftSizeForQuality((int) p.quality->load());
    for (auto& e : engines) e.prepare(sr, n);
    const int lat = engines[0].latency();
    dryDelay.setSize(2, lat + 1);
    dryDelay.clear();
    dryWrite = 0;
    latencySamples = lat;
    setLatencySamples(lat);
}

void StrataProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = samplesPerBlock;
    hostSampleRate = sampleRate;
    rebuildEngines();
    mixSm.reset(sampleRate, 0.05); mixSm.setCurrentAndTargetValue(p.mix->load() / 100.f);
    outSm.reset(sampleRate, 0.05); outSm.setCurrentAndTargetValue(Decibels::decibelsToGain(p.out->load()));
}

void StrataProcessor::parameterChanged(const String&, float) { triggerAsyncUpdate(); }

void StrataProcessor::handleAsyncUpdate()
{
    suspendProcessing(true);
    rebuildEngines();
    suspendProcessing(false);
}

strata::Settings StrataProcessor::readSettings() const
{
    strata::Settings s;
    float xs[4];
    for (int i = 0; i < 4; ++i) xs[i] = p.x[i]->load();
    std::sort(xs, xs + 4);
    for (int i = 0; i < 4; ++i) s.xover[i] = xs[i];

    bool anySolo = false;
    for (int b = 0; b < 5; ++b) anySolo |= p.solo[b]->load() > 0.5f;
    for (int b = 0; b < 5; ++b)
    {
        auto& bs = s.band[b];
        bs.mode = (int) p.mode[b]->load();
        bs.speed = p.speed[b]->load();
        bs.offsetEighths = (int) p.offset[b]->load();
        bs.pattern = (int) p.pattern[b]->load();
        bs.stutterIdx = (int) p.stutter[b]->load();
        bs.scratchIdx = (int) p.scrRate[b]->load();
        bs.scratchDepthMs = p.scrDepth[b]->load();
        const bool audible = p.mute[b]->load() < 0.5f && (! anySolo || p.solo[b]->load() > 0.5f);
        const float gdb = p.gain[b]->load();
        bs.gain = audible && gdb > -59.9f ? Decibels::decibelsToGain(gdb) : 0.f;
    }
    auto lin = [](float db) { return db <= -59.9f ? 0.f : Decibels::decibelsToGain(db); };
    s.gTonal = lin(p.gT->load()); s.gNoise = lin(p.gN->load()); s.gTrans = lin(p.gX->load());
    s.transientsDry = p.transDry->load() > 0.5f;
    const int cyc[4] = { 1, 2, 4, 8 };
    s.cycleBars = cyc[std::clamp((int) p.cycle->load(), 0, 3)];
    return s;
}

void StrataProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = std::min(buffer.getNumChannels(), 2);
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);

    // ---- musical time
    double bpm = 120.0, ppq = internalPpq;
    bool timeSigOk = true; float beatsPerBar = 4.f;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature()) { beatsPerBar = (float) ts->numerator * 4.f / (float) std::max(1, ts->denominator); }
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    timeSigOk = beatsPerBar > 0.f;
    bpm = jlimit(20.0, 400.0, bpm);
    hostBpm = (float) bpm;
    internalPpq = ppq + n / sr * bpm / 60.0;

    auto s = readSettings();
    if (timeSigOk) s.beatsPerBar = beatsPerBar;

    // ---- keep dry copy (latency aligned)
    const int dlen = dryDelay.getNumSamples();
    AudioBuffer<float> dryOut(nch, n);
    for (int c = 0; c < nch; ++c)
    {
        auto* in = buffer.getReadPointer(c);
        auto* d = dryDelay.getWritePointer(c);
        auto* o = dryOut.getWritePointer(c);
        int w = dryWrite;
        for (int i = 0; i < n; ++i)
        {
            d[w] = in[i];
            int r = w - (dlen - 1); if (r < 0) r += dlen;
            o[i] = d[r];
            if (++w >= dlen) w = 0;
        }
    }
    dryWrite = (dryWrite + n) % dlen;

    // ---- wet
    for (int c = 0; c < nch; ++c)
        engines[(size_t) c].process(buffer.getWritePointer(c), n, ppq, bpm, s);

    // ---- mix + output
    mixSm.setTargetValue(p.mix->load() / 100.f);
    outSm.setTargetValue(Decibels::decibelsToGain(p.out->load()));
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSm.getNextValue(), g = outSm.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            auto* o = buffer.getWritePointer(c);
            o[i] = (o[i] * m + dryOut.getReadPointer(c)[i] * (1.f - m)) * g;
        }
    }

    // ---- spectrum for the GUI (input analysis of channel 0)
    const auto& mags = engines[0].lastMagnitudes();
    const int K = engines[0].numBins(), N = engines[0].fftSize();
    const double norm = 0.318 * N;
    for (int i = 0; i < kSpecBins; ++i)
    {
        const double f0 = 20.0 * std::pow(1000.0, (double) i / kSpecBins);
        const double f1 = 20.0 * std::pow(1000.0, (double) (i + 1) / kSpecBins);
        int k0 = (int) (f0 * N / sr), k1 = std::max(k0, (int) (f1 * N / sr));
        k0 = jlimit(0, K - 1, k0); k1 = jlimit(0, K - 1, k1);
        float m = 0.f; for (int k = k0; k <= k1; ++k) m = std::max(m, mags[(size_t) k]);
        spectrum[(size_t) i].store((float) (20.0 * std::log10(m / norm + 1e-9)));
    }
}

// ------------------------------------------------------------ presets
namespace
{
struct BandP { int mode; float speed; int offset; int pattern; int stutter; int scr; float depth; };
struct Preset { const char* name; float x[4]; BandP b[5]; };
const Preset kPresets[] = {
    { "INIT / TRASPARENTE", { 180, 900, 3500, 9000 },
      {{ 0, 1, 0, 0, 2, 2, 120 }, { 0, 1, 0, 0, 2, 2, 120 }, { 0, 1, 0, 0, 2, 2, 120 }, { 0, 1, 0, 0, 2, 2, 120 }, { 0, 1, 0, 0, 2, 2, 120 }} },
    { "PRISMA 16", { 250, 1200, 4500, 12000 },
      {{ 0, 1, 0, 0, 2, 2, 120 }, { 0, .5f, 0, 0, 2, 2, 120 }, { 0, -1, 0, 0, 2, 2, 120 }, { 0, 1.5f, 0, 0, 2, 2, 120 }, { 0, 1, 0, 0, 2, 2, 120 }} },
    { "CASCATA ROTTA", { 180, 900, 3500, 9000 },
      {{ 0, 1, 0, 0, 2, 2, 120 }, { 2, 1, 0, 1, 2, 2, 120 }, { 1, 1, 3, 0, 2, 2, 120 }, { 3, 1, 0, 0, 2, 2, 120 }, { 4, 1, 0, 0, 2, 2, 120 }} },
    { "SCALINATA", { 150, 600, 2000, 6000 },
      {{ 1, 1, 0, 0, 2, 2, 120 }, { 1, 1, 1, 0, 2, 2, 120 }, { 1, 1, 2, 0, 2, 2, 120 }, { 1, 1, 3, 0, 2, 2, 120 }, { 1, 1, 4, 0, 2, 2, 120 }} },
    { "SLICER SPETTRALE", { 250, 1000, 3500, 9000 },
      {{ 2, 1, 0, 0, 2, 2, 120 }, { 2, 1, 0, 1, 2, 2, 120 }, { 2, 1, 0, 2, 2, 2, 120 }, { 2, 1, 0, 3, 2, 2, 120 }, { 2, 1, 0, 4, 2, 2, 120 }} },
    { "POLIRITMO", { 200, 800, 2500, 6000 },
      {{ 0, 1, 0, 0, 2, 2, 120 }, { 3, 1, 0, 0, 1, 2, 120 }, { 3, 1, 0, 0, 2, 2, 120 }, { 3, 1, 0, 0, 5, 2, 120 }, { 3, 1, 0, 0, 7, 2, 120 }} },
    { "VINILI", { 150, 700, 2500, 7000 },
      {{ 0, 1, 0, 0, 2, 2, 120 }, { 4, 1, 0, 0, 2, 0, 250 }, { 4, 1, 0, 0, 2, 1, 180 }, { 4, 1, 0, 0, 2, 2, 120 }, { 4, 1, 0, 0, 2, 3, 80 }} },
};
constexpr int kNumPresets = (int) (sizeof(kPresets) / sizeof(kPresets[0]));
}

int StrataProcessor::getNumPrograms() { return kNumPresets; }
const String StrataProcessor::getProgramName(int i) { return i >= 0 && i < kNumPresets ? String(kPresets[i].name) : String(); }
StringArray StrataProcessor::presetNames() const { StringArray a; for (auto& pr : kPresets) a.add(pr.name); return a; }
void StrataProcessor::setCurrentProgram(int i) { if (i >= 0 && i < kNumPresets) { currentPreset = i; applyPreset(i); } }

void StrataProcessor::applyPreset(int index)
{
    const auto& pr = kPresets[index];
    auto set = [this](const String& id, float plain)
    {
        if (auto* prm = apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    for (int i = 0; i < 4; ++i) set(ids::xover(i), pr.x[i]);
    for (int b = 0; b < 5; ++b)
    {
        const auto& bp = pr.b[b];
        set(ids::band(b, "mode"), (float) bp.mode); set(ids::band(b, "speed"), bp.speed);
        set(ids::band(b, "offset"), (float) bp.offset); set(ids::band(b, "pattern"), (float) bp.pattern);
        set(ids::band(b, "stutter"), (float) bp.stutter); set(ids::band(b, "scrRate"), (float) bp.scr);
        set(ids::band(b, "scrDepth"), bp.depth); set(ids::band(b, "gain"), 0.f);
        set(ids::band(b, "mute"), 0.f); set(ids::band(b, "solo"), 0.f);
    }
}

void StrataProcessor::randomizeBands(const std::array<bool, 5>& locked)
{
    Random r;
    auto set = [this](const String& id, float plain)
    {
        if (auto* prm = apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    const float speeds[] = { -1.f, -0.5f, 0.5f, 0.75f, 1.5f, 2.f, 0.25f };
    for (int b = 0; b < 5; ++b)
    {
        if (locked[(size_t) b]) continue;
        set(ids::band(b, "mode"), (float) r.nextInt(5));
        set(ids::band(b, "speed"), speeds[r.nextInt(7)]);
        set(ids::band(b, "offset"), (float) (1 + r.nextInt(7)));
        set(ids::band(b, "pattern"), (float) r.nextInt(6));
        set(ids::band(b, "stutter"), (float) r.nextInt(8));
        set(ids::band(b, "scrRate"), (float) r.nextInt(5));
        set(ids::band(b, "scrDepth"), 40.f + r.nextFloat() * 260.f);
    }
}

// ------------------------------------------------------------ state
void StrataProcessor::getStateInformation(MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("preset", currentPreset, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void StrataProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml(*xml);
            currentPreset = (int) vt.getProperty("preset", 0);
            apvts.replaceState(vt);
        }
}

AudioProcessorEditor* StrataProcessor::createEditor() { return new StrataEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StrataProcessor(); }
