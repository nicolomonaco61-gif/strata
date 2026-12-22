#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../core/Engine.h"
namespace ids { inline juce::String p(int point, const char* name) { return "p" + juce::String(point + 1) + "_" + name; } }
struct Rate { const char* name; double beats; };
inline constexpr Rate kRates[] { { "1/32", .125 }, { "1/16T", 1. / 6 }, { "1/16", .25 }, { "1/8T", 1. / 3 }, { "1/16.", .375 }, { "1/8", .5 }, { "1/4T", 2. / 3 }, { "1/8.", .75 },
    { "1/4", 1 }, { "1/4.", 1.5 }, { "1/2", 2 }, { "1 battuta", 4 }, { "2 battute", 8 }, { "4 battute", 16 }, { "8 battute", 32 } };
inline constexpr int kNumRates = (int) std::size(kRates);
inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    using namespace juce; AudioProcessorValueTreeState::ParameterLayout out;
    auto num = [&](const String& id, const String& name, NormalisableRange<float> r, float def, std::function<String(float)> text) {
        out.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction([text](float v, int) { return text(v); }))); };
    auto flag = [&](const String& id, const String& name, bool def, const char* on, const char* off) {
        out.add(std::make_unique<AudioParameterBool>(ParameterID { id, 1 }, name, def, AudioParameterBoolAttributes().withStringFromValueFunction([on, off](bool v, int) { return String(CharPointer_UTF8(v ? on : off)); }))); };
    auto hz = [](float v) { return v < 1000 ? String(roundToInt(v)) + " Hz" : String(v / 1000, 2) + " kHz"; };
    auto pct = [](float v) { return String(roundToInt(v * 100)) + " %"; };
    auto dB = [](float v) { return (v > 0.05f ? "+" : "") + String(v, 1) + " dB"; };
    auto oct = [](float v) { return String(v, 2) + " ott"; };
    auto logRange = [](float a, float b) { return NormalisableRange<float>(a, b, [](float lo, float hi, float x) { return lo * std::pow(hi / lo, x); }, [](float lo, float hi, float v) { return std::log(v / lo) / std::log(hi / lo); }); };
    const NormalisableRange<float> unit(0, 1);
    StringArray rates; for (auto& r : kRates) rates.add(r.name);
    const float f[5] { 600, 180, 1800, 4200, 9000 };
    for (int i = 0; i < 5; ++i) {
        const String n = "P" + String(i + 1) + " "; auto id = [i](const char* s) { return ids::p(i, s); };
        flag(id("on"), n + "Acceso", i == 0, "Acceso", "Spento");
        num(id("freq"), n + "Frequenza", logRange(20, 20000), f[i], hz); num(id("min"), n + "Limite basso", logRange(20, 20000), jmax(20.f, f[i] / 4), hz); num(id("max"), n + "Limite alto", logRange(20, 20000), jmin(20000.f, f[i] * 6), hz);
        num(id("width"), n + "Larghezza", logRange(1 / 6.f, 3), 1.4f, oct); num(id("wmin"), n + "Larghezza minima", logRange(1 / 6.f, 3), 0.5f, oct); num(id("wmax"), n + "Larghezza massima", logRange(1 / 6.f, 3), 2.4f, oct);
        num(id("voltage"), n + "Voltage", unit, 0.6f, pct); num(id("gain"), n + "Gain", { 0, 48 }, 28, dB); num(id("crumble"), n + "Decomposizione", unit, 0.45f, pct); num(id("feed"), n + "Presa", unit, 0.3f, pct); num(id("blend"), n + "Blend", unit, 0.8f, pct); num(id("contain"), n + "Contieni", unit, 0, pct);
        flag(id("link"), n + "Link", true, "Link", "Separati");
        for (int k = 0; k < 2; ++k) { const String a = k ? "size" : "pos", b = n + (k ? "Larghezza " : "Posizione ");
            flag(id((a + "Rnd").toRawUTF8()), b + "modo", false, "Casuale", "A tempo"); flag(id((a + "Smooth").toRawUTF8()), b + "passaggio", true, "Fluido", "Netto");
            out.add(std::make_unique<AudioParameterChoice>(ParameterID { id((a + "Rate").toRawUTF8()), 1 }, b + String(CharPointer_UTF8("velocità")), rates, 8)); num(id((a + "Irr").toRawUTF8()), b + String(CharPointer_UTF8("irregolarità")), unit, 0, pct); }
    }
    flag("subOn", "Sub pulito", true, "Acceso", "Spento"); num("subFreq", "Frequenza sub", logRange(40, 200), 100, hz);
    num("input", "Ingresso", { -24, 24 }, 0, dB); num("low", "Bassi", { -12, 12 }, 0, dB); num("high", "Alti", { -12, 12 }, 0, dB); num("warmth", "Calore", unit, 0.7f, pct); num("mix", "Mix", unit, 1, pct); num("output", "Uscita", { -24, 24 }, 0, dB);
    num("shift", "Sposta tutto", { -4, 4 }, 0, [oct](float v) { return (v > 0.005f ? "+" : "") + oct(v); }); num("wscale", "Allarga tutto", logRange(0.25f, 4), 1, [](float v) { return String(v, 2) + "x"; }); num("amount", "Movimento", unit, 1, pct);
    flag("repeat", "Ripetibile", true, "Acceso", "Spento"); out.add(std::make_unique<AudioParameterInt>(ParameterID { "seed", 1 }, "Sequenza casuale", 1, 9999, 1));
    return out;
}
