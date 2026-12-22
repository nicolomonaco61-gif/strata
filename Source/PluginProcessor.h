#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "StrataEngine.h"
#include <array>
#include <atomic>

class StrataProcessor : public juce::AudioProcessor,
                        private juce::AudioProcessorValueTreeState::Listener,
                        private juce::AsyncUpdater
{
public:
    StrataProcessor();
    ~StrataProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "STRATA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- for the GUI
    static constexpr int kSpecBins = 192;
    std::array<std::atomic<float>, kSpecBins> spectrum {};
    std::atomic<float> hostBpm { 120.f };
    std::atomic<int> latencySamples { 1024 };
    std::atomic<double> hostSampleRate { 44100.0 };
    juce::StringArray presetNames() const;
    juce::StringArray presetCategories() const;
    void randomizeBands(const std::array<bool, 5>& locked);
    void randomizeDadi();
    std::array<std::atomic<bool>, 16> dadiLocks {};
    std::atomic<int> dadiStep { -1 };
    std::atomic<float> sidechainLevel { 0.f };
    std::atomic<bool> sidechainConnected { false };

private:
    void parameterChanged(const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void rebuildEngines();
    strata::Settings readSettings() const;
    void applyPreset(int index);

    std::array<strata::ChannelEngine, 2> engines;
    juce::AudioBuffer<float> dryDelay;
    int dryWrite = 0;
    double sr = 44100.0;
    int maxBlock = 512;
    double internalPpq = 0.0;
    int currentPreset = 0;
    juce::SmoothedValue<float> mixSm, outSm;

    struct Cache
    {
        std::atomic<float>* quality; std::atomic<float>* cycle;
        std::atomic<float>* x[4];
        std::atomic<float>* mode[5]; std::atomic<float>* speed[5]; std::atomic<float>* offset[5];
        std::atomic<float>* pattern[5]; std::atomic<float>* stutter[5]; std::atomic<float>* scrRate[5];
        std::atomic<float>* scrDepth[5]; std::atomic<float>* gain[5]; std::atomic<float>* mute[5]; std::atomic<float>* solo[5];
        std::atomic<float>* gT; std::atomic<float>* gN; std::atomic<float>* gX; std::atomic<float>* transDry;
        std::atomic<float>* mix; std::atomic<float>* out;
    } p {};
    std::array<std::atomic<float>*, 16> dadiParams {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StrataProcessor)
};
