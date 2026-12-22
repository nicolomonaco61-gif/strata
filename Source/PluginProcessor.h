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

    // presets are handled by STRATA itself, never through the host's program list:
    // hosts call setCurrentProgram() when a project is reopened, which used to overwrite the saved sound
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "STRATA"; }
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
    // ---- factory presets
    int factoryCount() const;
    juce::String factoryName(int i) const;       // "DRUMS · NAME"
    juce::String factoryCategory(int i) const;
    void loadFactory(int i);
    // ---- user presets (Documents/STRATA/Presets/*.strata)
    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresets() const;
    bool saveUserPreset(const juce::String& name);
    bool loadUserPreset(const juce::File&);
    void stepPreset(int delta);                   // walks factory + user presets
    juce::String currentPresetName() const { const juce::ScopedLock sl(nameLock); return presetName; }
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
    juce::AudioBuffer<float> dryDelay, dryOut;
    int dryWrite = 0;
    double sr = 44100.0;
    int maxBlock = 512;
    double internalPpq = 0.0;
    int currentIndex = 0;                         // position in factory + user list
    juce::String presetName { "INIT / TRASPARENTE" };
    juce::CriticalSection nameLock;
    void setPresetName(const juce::String& n) { const juce::ScopedLock sl(nameLock); presetName = n; }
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
