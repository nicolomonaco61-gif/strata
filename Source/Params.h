#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "StrataEngine.h"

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
inline juce::StringArray cycles()    { return { "1 BAR", "2 BAR", "4 BAR", "8 BAR" }; }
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

    const int   mdef[5]  = { strata::Speed, strata::Slicer, strata::Layers, strata::Stutter, strata::Scratch };
    for (int b = 0; b < 5; ++b)
    {
        const String n = "B" + String(b + 1) + " ";
        l.add(std::make_unique<AudioParameterChoice>(pid(ids::band(b, "mode")), n + "Modalita", labels::modes(), mdef[b]));
        l.add(std::make_unique<AudioParameterFloat>(pid(ids::band(b, "speed")), n + "Velocita", NormalisableRange<float>(-2.f, 2.f, 0.01f), 1.0f));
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
    }

    auto db = [&](const char* id, const char* name, float def)
    { l.add(std::make_unique<AudioParameterFloat>(pid(id), name, NormalisableRange<float>(-60.f, 6.f, 0.1f), def, AudioParameterFloatAttributes().withLabel("dB"))); };
    db(ids::gT, "Tonale", 0.f);
    db(ids::gN, "Rumore", 0.f);
    db(ids::gX, "Transienti", 0.f);
    l.add(std::make_unique<AudioParameterBool>(pid(ids::transDry), "Transienti dry", true));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::mix), "Dry/Wet", NormalisableRange<float>(0.f, 100.f, 0.1f), 100.f, AudioParameterFloatAttributes().withLabel("%")));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::out), "Output", NormalisableRange<float>(-24.f, 12.f, 0.1f), 0.f, AudioParameterFloatAttributes().withLabel("dB")));
    return l;
}
