#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "StrataEngine.h"
#include <array>

namespace ids
{
inline juce::String band(int b, const char* name) { return "b" + juce::String(b + 1) + "_" + name; }
inline juce::String xover(int i) { return "x" + juce::String(i + 1); }
static const char* quality = "quality";
static const char* cycle = "cycle";
static const char* gT = "gT";
static const char* gN = "gN";
static const char* gX = "gX";
static const char* transDry = "transDry";
static const char* mix = "mix";
static const char* out = "out";
}

namespace labels
{
inline juce::StringArray modes()     { return { "VELOCITA'", "STRATI", "SLICER", "STUTTER", "SCRATCH" }; }
inline juce::StringArray modeShort() { return { juce::String::fromUTF8("VELOCITÀ"), "STRATI", "SLICER", "STUTTER", "SCRATCH" }; }
inline juce::StringArray patterns()  { return { "1-2-3-4", "1-1-3-3", "8-7-6-5", "1-4-7-2", "1-2-1-2", "1-1-1-1" }; }
inline juce::StringArray stutters()  { return { "1/2", "1/4", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" }; }
inline juce::StringArray scratches() { return { "1 BAR", "1/2", "1/4", "1/8", "1/16" }; }
inline juce::StringArray qualities() { return { "LOW LAT", "BAL", "HQ" }; }
inline const std::array<float, 13>& speedValues()
{ static const std::array<float, 13> v {{ -2.f, -1.5f, -1.f, -0.75f, -0.5f, -0.25f, 0.f, 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f }}; return v; }
inline juce::StringArray speedLabels()
{
    juce::StringArray a;
    for (auto v : speedValues()) a.add(juce::String::fromUTF8("×") + (v > 0 ? "" : "") + juce::String(v, (std::abs(v - std::round(v)) < 0.01f) ? 0 : (std::abs(v * 2 - std::round(v * 2)) < 0.01f ? 1 : 2)));
    a.set(6, "FERMO");
    return a;
}
inline int speedIndexFor(float v)
{
    int best = 10; float bd = 99.f;
    for (int i = 0; i < 13; ++i) { const float d = std::abs(speedValues()[(size_t) i] - v); if (d < bd) { bd = d; best = i; } }
    return best;
}
inline juce::StringArray octaves()   { return { "-2", "-1", "0", "+1", "+2" }; }
inline juce::StringArray cycles()    { return { "1 BAR", "2 BAR", "4 BAR", "8 BAR" }; }
inline juce::StringArray notes()     { return { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; }
inline juce::StringArray chords()    { return { "MAG", "MIN", "MIN7", "MAJ7", "5", "SUS4", "SC.MIN", "SC.MAG" }; }
inline juce::StringArray chordSuffix() { return { "", "m", "m7", "maj7", "5", "sus4", " minore", " maggiore" }; }
inline juce::StringArray dadiOps()   { return { "ORIGINALE", "SPECCHIO", "OTTAVA GIU", "ALIENO", "FREEZE", "REVERSE", "STUTTER", "SCHELETRO" }; }
inline juce::StringArray dadiGlyph() { return { juce::String::fromUTF8("·"), "M", juce::String::fromUTF8("↓"), "A", "F", "R", "S", "K" }; }
inline juce::StringArray bandsN()    { return { "16", "24", "40", "64" }; }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pid = [](const String& id) { return ParameterID { id, 1 }; };

    l.add(std::make_unique<AudioParameterChoice>(pid(ids::quality), "Qualita", labels::qualities(), 0));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::cycle), "Ciclo velocita", labels::cycles(), 0));

    const float xdef[4] = { 180.f, 900.f, 3500.f, 9000.f };
    for (int i = 0; i < 4; ++i)
    {
        NormalisableRange<float> r(40.f, 18000.f, 1.f); r.setSkewForCentre(1000.f);
        l.add(std::make_unique<AudioParameterFloat>(pid(ids::xover(i)), "Divisore " + String(i + 1), r, xdef[i],
                AudioParameterFloatAttributes().withLabel("Hz")));
    }

    const int   mdef[5]  = { strata::Speed, strata::Speed, strata::Speed, strata::Speed, strata::Speed };
    for (int b = 0; b < 5; ++b)
    {
        const String n = "B" + String(b + 1) + " ";
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "mode")), n + "Modalita", labels::modes(), mdef[b]));
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "speed")), n + "Velocita", labels::speedLabels(), 10));
        l.add(std::make_unique<AudioParameterInt>(pid(ids::band(b, "offset")), n + "Strati", 0, 7, 3));
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "pattern")), n + "Slicer", labels::patterns(), 1));
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "stutter")), n + "Stutter", labels::stutters(), 2));
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "scrRate")), n + "Scratch velocita", labels::scratches(), 2));
        l.add(std::make_unique<AudioParameterFloat>(pid(ids::band(b, "scrDepth")), n + "Scratch profondita", NormalisableRange<float>(10.f, 500.f, 1.f), 120.f,
                AudioParameterFloatAttributes().withLabel("ms")));
        l.add(std::make_unique<AudioParameterFloat>(pid(ids::band(b, "gain")), n + "Volume", NormalisableRange<float>(-60.f, 6.f, 0.1f), 0.f,
                AudioParameterFloatAttributes().withLabel("dB")));
        l.add(std::make_unique<AudioParameterBool>(pid(ids::band(b, "mute")), n + "Mute", false));
        l.add(std::make_unique<AudioParameterBool>(pid(ids::band(b, "solo")), n + "Solo", false));
        l.add(std::make_unique<AudioParameterBool>(pid(ids::band(b, "rev")), n + "Reverse", false));
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "oct")), n + "Ottava", labels::octaves(), 2));
    }

    auto db = [&](const char* id, const char* name, float def)
    { l.add(std::make_unique<AudioParameterFloat>(pid(id), name, NormalisableRange<float>(-60.f, 6.f, 0.1f), def, AudioParameterFloatAttributes().withLabel("dB"))); };
    db(ids::gT, "Tonale", 0.f);
    db(ids::gN, "Rumore", 0.f);
    db(ids::gX, "Transienti", 0.f);
    l.add(std::make_unique<AudioParameterBool>(pid(ids::transDry), "Transienti dry", true));
    l.add(std::make_unique<AudioParameterBool>(pid("delta"), "Ascolta solo l'effetto", false));
    // ---- MATTER modules
    auto pct = [&](const char* id, const char* name, float def)
    { l.add(std::make_unique<AudioParameterFloat>(pid(id), name, NormalisableRange<float>(0.f, 100.f, 0.1f), def, AudioParameterFloatAttributes().withLabel("%"))); };
    l.add(std::make_unique<AudioParameterBool>(pid("intona_on"), "Intona on", false));
    l.add(std::make_unique<AudioParameterChoice>(pid("intona_root"), "Intona tonica", labels::notes(), 0));
    l.add(std::make_unique<AudioParameterChoice>(pid("intona_chord"), "Intona accordo", labels::chords(), 2));
    pct("intona_str", "Intona forza", 100.f);
    l.add(std::make_unique<AudioParameterChoice>(pid("intona_oct"), "Intona ottava", labels::octaves(), 2));
    l.add(std::make_unique<AudioParameterBool>(pid("mirror_on"), "Specchio on", false));
    { NormalisableRange<float> r(100.f, 4000.f, 1.f); r.setSkewForCentre(650.f);
      l.add(std::make_unique<AudioParameterFloat>(pid("mirror_pivot"), "Specchio pivot", r, 650.f, AudioParameterFloatAttributes().withLabel("Hz"))); }
    pct("mirror_mix", "Specchio mix", 100.f);
    l.add(std::make_unique<AudioParameterBool>(pid("casc_on"), "Cascata on", false));
    l.add(std::make_unique<AudioParameterFloat>(pid("casc_ms"), "Cascata tempo", NormalisableRange<float>(50.f, 1000.f, 1.f), 480.f, AudioParameterFloatAttributes().withLabel("ms")));
    l.add(std::make_unique<AudioParameterFloat>(pid("casc_fb"), "Cascata feedback", NormalisableRange<float>(0.f, 95.f, 0.1f), 60.f, AudioParameterFloatAttributes().withLabel("%")));
    pct("casc_mix", "Cascata mix", 100.f);
    l.add(std::make_unique<AudioParameterChoice>(pid("casc_dir"), "Cascata direzione", StringArray { "ACUTI DOPO", "BASSI DOPO" }, 0));
    l.add(std::make_unique<AudioParameterBool>(pid("dadi_on"), "Dadi on", false));
    l.add(std::make_unique<AudioParameterChoice>(pid("dadi_rate"), "Dadi step", StringArray { "1/16", "1/8" }, 0));
    pct("dadi_chaos", "Dadi caos", 40.f);
    {
        const int def[16] = { 0,1,0,4,2,0,5,0,3,6,0,7,1,0,6,4 };
        for (int i = 0; i < 16; ++i)
            l.add(std::make_unique<AudioParameterChoice>(pid("dadi_s" + String(i + 1)), "Dadi step " + String(i + 1), labels::dadiOps(), def[i]));
    }
    l.add(std::make_unique<AudioParameterBool>(pid("suona_on"), "Suona on", false));
    pct("suona_mix", "Suona mix", 100.f);
    pct("suona_hits", "Suona colpi", 50.f);
    l.add(std::make_unique<AudioParameterChoice>(pid("suona_bands"), "Suona bande", labels::bandsN(), 2));

    l.add(std::make_unique<AudioParameterFloat>(pid(ids::mix), "Dry/Wet", NormalisableRange<float>(0.f, 100.f, 0.1f), 100.f, AudioParameterFloatAttributes().withLabel("%")));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::out), "Output", NormalisableRange<float>(-24.f, 12.f, 0.1f), 0.f, AudioParameterFloatAttributes().withLabel("dB")));
    return l;
}
