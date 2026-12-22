#pragma once
#include "Params.h"
class BriciolaProcessor : public juce::AudioProcessor {
public:
    BriciolaProcessor();
    void prepareToPlay(double, int) override; void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Briciola"; }
    bool acceptsMidi() const override { return false; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram(int) override {} const juce::String getProgramName(int) override { return {}; } void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override; void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    // patterns: kind 0 = position, 1 = width. Written by the interface, read by the audio thread.
    scintilla::Pattern pattern(int point, int kind) const; void setPattern(int point, int kind, const scintilla::Pattern&);
    scintilla::Motion motion(int point, int kind) const;
    float value(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    void set(const juce::String& id, float realValue);
    scintilla::PointParams point(int) const; scintilla::Engine::Place place(int point, double beats) const; int count() const { int n = 0; for (auto& r : raw) n += *r.on > .5f; return n; }
    std::atomic<int> held { -1 }; // a dot in the user's hand stands still
    std::atomic<uint32_t> blocks { 0 }; double viewBeats = 0; // interface clock: keeps going when the host sends no audio
    uint32_t seed() const { return liveSeed.load(); }
    juce::ValueTree fullState(); void applyState(const juce::ValueTree&);
    juce::String presetName { "Iniziale" };
    // for the graph
    std::array<std::atomic<float>, 5> liveFreq {}, liveWidth {}, liveArc {}; std::atomic<double> liveBeats { 0 }, liveBpm { 120 };
    static constexpr int kScope = 1 << 14; std::array<std::atomic<float>, kScope> scope {}; std::atomic<int> scopePos { 0 };
private:
    struct Slot { std::array<std::atomic<float>, 32> v {}; std::atomic<int> n { 0 }; }; Slot slots[5][2];
    struct Raw { std::atomic<float>*on, *freq, *travel, *width, *wvar, *voltage, *gain, *crumble, *feed, *blend, *contain, *hold[2], *rnd[2], *smooth[2], *rate[2], *irr[2]; } raw[5];
    std::atomic<float>*subOn, *subFreq, *input, *low, *high, *warmth, *mix, *output, *shift, *wscale, *amount, *repeat, *seedParam;
    void pull(); scintilla::Engine engine; std::vector<float> spare; double beats = 0; bool wasPlaying = false; std::atomic<uint32_t> liveSeed { 1 }; uint32_t fresh = 1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BriciolaProcessor)
};
