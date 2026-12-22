#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <map>

using namespace juce;

StrataProcessor::StrataProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                      .withOutput("Output", AudioChannelSet::stereo(), true)
                                      .withInput("Sidechain", AudioChannelSet::stereo(), false)),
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
    for (int i = 0; i < 16; ++i) dadiParams[(size_t) i] = g("dadi_s" + String(i + 1));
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
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet(true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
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
    dryOut.setSize(2, jmax(1, samplesPerBlock) * 2);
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
        bs.speed = labels::speedValues()[(size_t) jlimit(0, 12, (int) p.speed[b]->load())];
        bs.offsetEighths = (int) p.offset[b]->load();
        bs.pattern = (int) p.pattern[b]->load();
        bs.stutterIdx = (int) p.stutter[b]->load();
        bs.scratchIdx = (int) p.scrRate[b]->load();
        bs.scratchDepthMs = p.scrDepth[b]->load();
        const bool audible = p.mute[b]->load() < 0.5f && (! anySolo || p.solo[b]->load() > 0.5f);
        const float gdb = p.gain[b]->load();
        bs.gain = audible && gdb > -59.9f ? Decibels::decibelsToGain(gdb) : 0.f;
        bs.reverse = apvts.getRawParameterValue(ids::band(b, "rev"))->load() > 0.5f;
        bs.octave = (int) apvts.getRawParameterValue(ids::band(b, "oct"))->load() - 2;
    }
    auto lin = [](float db) { return db <= -59.9f ? 0.f : Decibels::decibelsToGain(db); };
    s.gTonal = lin(p.gT->load()); s.gNoise = lin(p.gN->load()); s.gTrans = lin(p.gX->load());
    s.transientsDry = p.transDry->load() > 0.5f;
    const int cyc[4] = { 1, 2, 4, 8 };
    s.cycleBars = cyc[std::clamp((int) p.cycle->load(), 0, 3)];

    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    s.intonaOn = v("intona_on") > 0.5f; s.root = (int) v("intona_root"); s.chord = (int) v("intona_chord"); s.strength = v("intona_str") / 100.f; s.intonaOct = (int) v("intona_oct") - 2;
    s.mirrorOn = v("mirror_on") > 0.5f; s.pivot = v("mirror_pivot"); s.mirrorMix = v("mirror_mix") / 100.f;
    s.cascOn = v("casc_on") > 0.5f; s.cascMs = v("casc_ms"); s.cascFb = v("casc_fb") / 100.f; s.cascMix = v("casc_mix") / 100.f; s.cascHighLate = v("casc_dir") < 0.5f;
    s.dadiOn = v("dadi_on") > 0.5f; s.dadiRate = (int) v("dadi_rate");
    for (int i = 0; i < 16; ++i) s.dadiOps[i] = (int) dadiParams[(size_t) i]->load();
    s.suonaOn = v("suona_on") > 0.5f; s.suonaMix = v("suona_mix") / 100.f; s.suonaHits = v("suona_hits") / 100.f;
    const int nb[4] = { 16, 24, 40, 64 }; s.suonaBands = nb[std::clamp((int) v("suona_bands"), 0, 3)];
    return s;
}

void StrataProcessor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    auto mainBuf = getBusBuffer(buffer, false, 0);
    const int n = buffer.getNumSamples();
    const int nch = std::min(mainBuf.getNumChannels(), 2);
    const float* scPtr[2] { nullptr, nullptr };
    bool scOn = false;
    if (getBusCount(true) > 1)
        if (auto* bus = getBus(true, 1); bus != nullptr && bus->isEnabled())
        {
            auto scBuf = getBusBuffer(buffer, true, 1);
            if (scBuf.getNumChannels() > 0)
            {
                scOn = true;
                scPtr[0] = scBuf.getReadPointer(0);
                scPtr[1] = scBuf.getReadPointer(std::min(1, scBuf.getNumChannels() - 1));
            }
        }
    sidechainConnected = scOn;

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
    if (dryOut.getNumChannels() < nch || dryOut.getNumSamples() < n) dryOut.setSize(2, n, false, false, true);
    for (int c = 0; c < nch; ++c)
    {
        auto* in = mainBuf.getReadPointer(c);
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
        engines[(size_t) c].process(mainBuf.getWritePointer(c), n, ppq, bpm, s, scPtr[c]);
    dadiStep = engines[0].currentDadiStep();
    sidechainLevel = scOn ? engines[0].sidechainLevel() : 0.f;

    // ---- mix + output
    const bool delta = apvts.getRawParameterValue("delta")->load() > 0.5f;
    mixSm.setTargetValue(p.mix->load() / 100.f);
    outSm.setTargetValue(Decibels::decibelsToGain(p.out->load()));
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSm.getNextValue(), g = outSm.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            auto* o = mainBuf.getWritePointer(c);
            const float d = dryOut.getReadPointer(c)[i];
            o[i] = (delta ? (o[i] - d) * m : (o[i] * m + d * (1.f - m))) * g;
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
struct Preset { const char* cat; const char* name; std::vector<std::pair<String, float>> v; };
float S(float speed) { return (float) labels::speedIndexFor(speed); }
std::vector<std::pair<String, float>> allModes(int m) { std::vector<std::pair<String, float>> r; for (int b = 1; b <= 5; ++b) r.push_back({ "b" + String(b) + "_mode", (float) m }); return r; }
std::vector<std::pair<String, float>> join(std::vector<std::pair<String, float>> a, std::initializer_list<std::pair<String, float>> b) { a.insert(a.end(), b.begin(), b.end()); return a; }
enum { SPD = 0, STR = 1, SLI = 2, STU = 3, SCR = 4 };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        { "", "INIT / TRASPARENTE", allModes(SPD) },
        // ------------------------------------------------ DRUMS
        { "DRUMS", "CM7 INTONATA", join(allModes(SPD), { { "intona_on", 1 }, { "intona_root", 0 }, { "intona_chord", 2 }, { "intona_str", 100 } }) },
        { "DRUMS", "SPECCHIO", join(allModes(SPD), { { "mirror_on", 1 }, { "mirror_pivot", 650 }, { "mirror_mix", 100 } }) },
        { "DRUMS", "CODE IN CASCATA", join(allModes(SPD), { { "casc_on", 1 }, { "casc_ms", 480 }, { "casc_fb", 60 }, { "casc_mix", 100 } }) },
        { "DRUMS", "DADI GLITCH", join(allModes(SPD), { { "dadi_on", 1 }, { "dadi_chaos", 40 } }) },
        { "DRUMS", "POLIRITMO", { { "x1", 200 }, { "x2", 800 }, { "x3", 2500 }, { "x4", 6000 },
            { "b1_mode", SPD }, { "b2_mode", STU }, { "b2_stutter", 1 }, { "b3_mode", STU }, { "b3_stutter", 2 },
            { "b4_mode", STU }, { "b4_stutter", 5 }, { "b5_mode", STU }, { "b5_stutter", 7 } } },
        { "DRUMS", "SCRATCH BREAK", { { "x1", 150 }, { "x2", 700 }, { "x3", 2500 }, { "x4", 7000 },
            { "b1_mode", SPD }, { "b2_mode", SCR }, { "b2_scrRate", 2 }, { "b2_scrDepth", 200 },
            { "b3_mode", SCR }, { "b3_scrRate", 3 }, { "b3_scrDepth", 150 }, { "b4_mode", STR }, { "b4_offset", 1 },
            { "b5_mode", STU }, { "b5_stutter", 5 } } },
        { "DRUMS", "SOLO CORPI", join(allModes(SPD), { { "gX", -60 }, { "casc_on", 1 }, { "casc_ms", 300 }, { "casc_fb", 45 }, { "casc_mix", 60 } }) },
        { "DRUMS", "SOLO COLPI", join(allModes(SPD), { { "gT", -60 }, { "gN", -60 }, { "gX", 3 } }) },
        { "DRUMS", "METALLO", join(allModes(SPD), { { "intona_on", 1 }, { "intona_chord", 6 }, { "intona_str", 100 },
            { "mirror_on", 1 }, { "mirror_pivot", 1500 }, { "mirror_mix", 50 } }) },
        { "DRUMS", "SUONA IL SYNTH", join(allModes(SPD), { { "suona_on", 1 }, { "suona_mix", 100 }, { "suona_hits", 50 } }) },
        // ------------------------------------------------ MELODIE
        { "MELODIE", "PRISMA 16", { { "x1", 250 }, { "x2", 1200 }, { "x3", 4500 }, { "x4", 12000 },
            { "b1_mode", SPD }, { "b1_speed", S(1) }, { "b2_mode", SPD }, { "b2_speed", S(.5f) }, { "b3_mode", SPD }, { "b3_speed", S(-1) },
            { "b4_mode", SPD }, { "b4_speed", S(1.5f) }, { "b5_mode", SPD }, { "b5_speed", S(1) } } },
        { "MELODIE", "SCALINATA", { { "x1", 150 }, { "x2", 600 }, { "x3", 2000 }, { "x4", 6000 },
            { "b1_mode", STR }, { "b1_offset", 0 }, { "b2_mode", STR }, { "b2_offset", 1 }, { "b3_mode", STR }, { "b3_offset", 2 },
            { "b4_mode", STR }, { "b4_offset", 3 }, { "b5_mode", STR }, { "b5_offset", 4 } } },
        { "MELODIE", "SLICER SPETTRALE", { { "x1", 250 }, { "x2", 1000 }, { "x3", 3500 }, { "x4", 9000 },
            { "b1_mode", SLI }, { "b1_pattern", 0 }, { "b2_mode", SLI }, { "b2_pattern", 1 }, { "b3_mode", SLI }, { "b3_pattern", 2 },
            { "b4_mode", SLI }, { "b4_pattern", 3 }, { "b5_mode", SLI }, { "b5_pattern", 4 } } },
        { "MELODIE", "VINILI", { { "x1", 150 }, { "x2", 700 }, { "x3", 2500 }, { "x4", 7000 },
            { "b1_mode", SPD }, { "b2_mode", SCR }, { "b2_scrRate", 0 }, { "b2_scrDepth", 250 }, { "b3_mode", SCR }, { "b3_scrRate", 1 }, { "b3_scrDepth", 180 },
            { "b4_mode", SCR }, { "b4_scrRate", 2 }, { "b4_scrDepth", 120 }, { "b5_mode", SCR }, { "b5_scrRate", 3 }, { "b5_scrDepth", 80 } } },
        { "MELODIE", "CASCATA ROTTA", { { "b1_mode", SPD }, { "b2_mode", SLI }, { "b2_pattern", 1 }, { "b3_mode", STR }, { "b3_offset", 3 },
            { "b4_mode", STU }, { "b4_stutter", 2 }, { "b5_mode", SCR }, { "b5_scrRate", 2 } } },
        { "MELODIE", "NUVOLA", { { "cycle", 2 }, { "gX", -60 },
            { "b1_mode", SPD }, { "b1_speed", S(1) }, { "b2_mode", SPD }, { "b2_speed", S(.5f) }, { "b3_mode", SPD }, { "b3_speed", S(.25f) },
            { "b4_mode", SPD }, { "b4_speed", S(0) }, { "b5_mode", SPD }, { "b5_speed", S(.25f) },
            { "casc_on", 1 }, { "casc_ms", 700 }, { "casc_fb", 75 }, { "casc_mix", 50 } } },
        { "MELODIE", "ALIENO", join(allModes(SPD), { { "mirror_on", 1 }, { "mirror_pivot", 1200 }, { "mirror_mix", 60 },
            { "intona_on", 1 }, { "intona_chord", 5 }, { "intona_str", 80 } }) },
        { "MELODIE", "ARPEGGIO SPEZZATO", { { "b1_mode", SPD }, { "b2_mode", SLI }, { "b2_pattern", 3 }, { "b3_mode", SLI }, { "b3_pattern", 2 },
            { "b4_mode", SLI }, { "b4_pattern", 1 }, { "b5_mode", SPD },
            { "intona_on", 1 }, { "intona_chord", 3 }, { "intona_str", 100 } } },
        { "MELODIE", "REVERSE AIR", { { "b1_mode", SPD }, { "b2_mode", SPD }, { "b3_mode", SPD }, { "b4_mode", SPD }, { "b4_speed", S(-1) },
            { "b5_mode", SPD }, { "b5_speed", S(-1) }, { "casc_on", 1 }, { "casc_ms", 300 }, { "casc_fb", 30 }, { "casc_mix", 40 } } },
    };
    return p;
}
}

int StrataProcessor::factoryCount() const { return (int) presets().size(); }
String StrataProcessor::factoryCategory(int i) const { return i >= 0 && i < factoryCount() ? String(presets()[(size_t) i].cat) : String(); }
String StrataProcessor::factoryName(int i) const
{
    if (i < 0 || i >= factoryCount()) return {};
    const auto& pr = presets()[(size_t) i];
    return String(pr.cat).isEmpty() ? String(pr.name) : String(pr.cat) + String::fromUTF8(" · ") + pr.name;
}
void StrataProcessor::loadFactory(int i)
{
    if (i < 0 || i >= factoryCount()) return;
    currentIndex = i;
    applyPreset(i);
    setPresetName(factoryName(i));
}

File StrataProcessor::userPresetFolder()
{
    return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("STRATA").getChildFile("Presets");
}
Array<File> StrataProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles(File::findFiles, false, "*.strata");
    files.sort();
    return files;
}
bool StrataProcessor::saveUserPreset(const String& rawName)
{
    const String name = File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = userPresetFolder();
    if (! dir.createDirectory()) return false;
    // write every parameter's current value directly (no reliance on the value tree being up to date)
    XmlElement xml(apvts.state.getType().toString());
    xml.setAttribute("strataPresetName", name);
    xml.setAttribute("strataVersion", JucePlugin_VersionString);
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*>(prm))
        {
            if (rp->getParameterID() == "delta") continue;
            auto* e = xml.createNewChildElement("PARAM");
            e->setAttribute("id", rp->getParameterID());
            e->setAttribute("value", (double) rp->convertFrom0to1(rp->getValue()));
        }
    String locks; for (auto& l : dadiLocks) locks << (l.load() ? "1" : "0");
    xml.setAttribute("dadiLocks", locks);
    const auto f = dir.getChildFile(name + ".strata");
    if (! xml.writeTo(f)) return false;
    setPresetName(String::fromUTF8("MIO · ") + name);
    const auto list = userPresets();
    currentIndex = factoryCount() + jmax(0, list.indexOf(f));
    return true;
}
bool StrataProcessor::loadUserPreset(const File& f)
{
    auto xml = XmlDocument::parse(f);
    if (xml == nullptr || ! xml->hasTagName(apvts.state.getType())) return false;
    // everything the preset doesn't mention goes back to default, then the preset's values (quality, mix and output included)
    std::map<String, float> values;
    for (auto* child : xml->getChildWithTagNameIterator("PARAM"))
        values[child->getStringAttribute("id")] = (float) child->getDoubleAttribute("value");
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*>(prm))
        {
            const auto id = rp->getParameterID();
            if (id == "delta") continue;
            auto it = values.find(id);
            rp->setValueNotifyingHost(it != values.end() ? rp->convertTo0to1(it->second) : rp->getDefaultValue());
        }
    const String locks = xml->getStringAttribute("dadiLocks");
    for (int i = 0; i < 16; ++i) dadiLocks[(size_t) i] = locks.length() > i && locks[i] == '1';
    setPresetName(String::fromUTF8("MIO · ") + f.getFileNameWithoutExtension());
    const auto list = userPresets();
    currentIndex = factoryCount() + jmax(0, list.indexOf(f));
    return true;
}
void StrataProcessor::stepPreset(int d)
{
    const auto list = userPresets();
    const int n = factoryCount() + list.size();
    const int i = ((currentIndex + d) % n + n) % n;
    if (i < factoryCount()) loadFactory(i);
    else loadUserPreset(list[i - factoryCount()]);
}

void StrataProcessor::applyPreset(int index)
{
    // everything back to default (except quality, mix, output, delta), then the preset's values
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*>(prm))
        {
            const auto id = rp->getParameterID();
            if (id == ids::quality || id == ids::mix || id == ids::out || id == "delta") continue;
            rp->setValueNotifyingHost(rp->getDefaultValue());
        }
    for (auto& kv : presets()[(size_t) index].v)
        if (auto* prm = apvts.getParameter(kv.first)) prm->setValueNotifyingHost(prm->convertTo0to1(kv.second));
}

void StrataProcessor::randomizeBands(const std::array<bool, 5>& locked)
{
    Random r;
    auto set = [this](const String& id, float plain)
    {
        if (auto* prm = apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    const float speeds[] = { -1.f, -0.5f, 0.5f, 0.25f, 1.5f, 2.f, -2.f };
    for (int b = 0; b < 5; ++b)
    {
        if (locked[(size_t) b]) continue;
        set(ids::band(b, "mode"), (float) r.nextInt(5));
        set(ids::band(b, "speed"), (float) labels::speedIndexFor(speeds[r.nextInt(7)]));
        set(ids::band(b, "offset"), (float) (1 + r.nextInt(7)));
        set(ids::band(b, "pattern"), (float) r.nextInt(6));
        set(ids::band(b, "stutter"), (float) r.nextInt(8));
        set(ids::band(b, "scrRate"), (float) r.nextInt(5));
        set(ids::band(b, "scrDepth"), 40.f + r.nextFloat() * 260.f);
    }
}

void StrataProcessor::randomizeDadi()
{
    Random r;
    const float chaos = apvts.getRawParameterValue("dadi_chaos")->load() / 100.f;
    for (int i = 0; i < 16; ++i)
    {
        if (dadiLocks[(size_t) i].load()) continue;
        const int op = r.nextFloat() < chaos ? 1 + r.nextInt(strata::NumDadiOps - 1) : 0;
        if (auto* prm = apvts.getParameter("dadi_s" + String(i + 1))) prm->setValueNotifyingHost(prm->convertTo0to1((float) op));
    }
}

// ------------------------------------------------------------ state
void StrataProcessor::getStateInformation(MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", currentPresetName(), nullptr);
    state.setProperty("presetIndex", currentIndex, nullptr);
    String locks; for (auto& l : dadiLocks) locks << (l.load() ? "1" : "0");
    state.setProperty("dadiLocks", locks, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void StrataProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml(*xml);
            setPresetName(vt.getProperty("presetName", "INIT / TRASPARENTE").toString());
            currentIndex = (int) vt.getProperty("presetIndex", 0);
            vt.removeProperty("presetName", nullptr); vt.removeProperty("presetIndex", nullptr); vt.removeProperty("preset", nullptr);
            const String locks = vt.getProperty("dadiLocks", "").toString();
            for (int i = 0; i < 16; ++i) dadiLocks[(size_t) i] = locks.length() > i && locks[i] == '1';
            apvts.replaceState(vt);
        }
}

AudioProcessorEditor* StrataProcessor::createEditor() { return new StrataEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StrataProcessor(); }
