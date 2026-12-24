// Create and destroy the processor + editor repeatedly, pumping the message
// loop, to catch use-after-free / destruction-order bugs under AddressSanitizer.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginEditor.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static void pump(int ms) {
    juce::Timer::callAfterDelay(ms, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    for (int round = 0; round < 3; ++round) {
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        p->setPlayConfigDetails(2, 2, 44100, 512);
        p->prepareToPlay(44100, 512);
        juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer m;
        for (int b = 0; b < 10; ++b) { buf.clear(); p->processBlock(buf, m); }

        auto* ed = p->createEditor();
        ed->setSize(1080, 720);
        pump(250);
        // exercise both pages and a parameter that rebuilds the engines
        if (auto* se = dynamic_cast<StrataEditor*>(ed)) {
            if (auto* sp = dynamic_cast<StrataProcessor*>(p.get())) {
                auto* q = sp->apvts.getParameter(ids::quality);
                q->setValueNotifyingHost(q->convertTo0to1(2.f));   // -> async rebuild
            }
        }
        pump(150);
        for (int b = 0; b < 5; ++b) { buf.clear(); p->processBlock(buf, m); }
        pump(100);
        // destroy editor first (as a host does on window close), then processor
        delete ed;
        pump(100);
        p.reset();
        if (strata_assets::allocated()) { std::printf("FAIL: assets still allocated after editor closed\n"); return 1; }
        std::printf("round %d ok (assets freed)\n", round);
    }
    std::printf("TEARDOWN TEST PASSED\n");
    return 0;
}
