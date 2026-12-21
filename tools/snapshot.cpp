#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginEditor.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
    p->setPlayConfigDetails(2, 2, 44100, 512);
    p->prepareToPlay(44100, 512);
    // feed some audio
    juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer m; juce::Random r;
    for (int blk = 0; blk < 200; ++blk)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = (blk * 512 + i) / 44100.0;
            float v = 0.3f * (float) std::sin(2 * juce::MathConstants<double>::pi * 110 * t) + 0.15f * (float) std::sin(2 * juce::MathConstants<double>::pi * 440 * t)
                    + 0.08f * (float) std::sin(2 * juce::MathConstants<double>::pi * 1760 * t) + 0.03f * (r.nextFloat() - 0.5f);
            buf.setSample(0, i, v); buf.setSample(1, i, v);
        }
        p->processBlock(buf, m);
    }
    if (auto* sp = dynamic_cast<StrataProcessor*>(p.get()))
        for (auto id : { "intona_on", "casc_on", "dadi_on" })
            if (auto* prm = sp->apvts.getParameter(id)) prm->setValueNotifyingHost(1.f);
    std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(1200, 800);
    juce::Timer::callAfterDelay(1200, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); }); juce::MessageManager::getInstance()->runDispatchLoop();
    for (int pg = 0; pg < 2; ++pg)
    {
        if (pg == 1) { // click MATTER tab
            std::function<void(juce::Component*)> find = [&](juce::Component* c) {
                if (dynamic_cast<TimePage*>(c)) c->setVisible(false);
                if (dynamic_cast<MatterPage*>(c)) c->setVisible(true);
                for (auto* ch : c->getChildren()) find(ch); };
            find(ed.get());
            juce::Timer::callAfterDelay(300, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); }); juce::MessageManager::getInstance()->runDispatchLoop();
        }
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File f(juce::String(argv[1]) + "_" + juce::String(pg) + ".png");
        f.deleteFile(); juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(img, os);
    }
    ed.reset(); p.reset();
    return 0;
}
