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
    if (auto* sp = dynamic_cast<StrataProcessor*>(p.get()))
    {
        auto* prm = sp->apvts.getParameter("b2_mode");
        prm->setValueNotifyingHost(prm->convertTo0to1(3.f));
        std::printf("save=%d\n", (int) sp->saveUserPreset("test zz"));
        prm->setValueNotifyingHost(prm->convertTo0to1(0.f));
        sp->setCurrentProgram(5);   // host program change must not change anything now
        std::printf("after host program change b2_mode=%.0f\n", sp->apvts.getRawParameterValue("b2_mode")->load());
        auto list = sp->userPresets();
        const bool ok = sp->loadUserPreset(list[0]);
        std::printf("user presets=%d load=%d b2_mode=%.0f name=%s\n", list.size(), (int) ok,
                    sp->apvts.getRawParameterValue("b2_mode")->load(), sp->currentPresetName().toRawUTF8());
        juce::MemoryBlock mb; sp->getStateInformation(mb); sp->loadFactory(3); sp->setStateInformation(mb.getData(), (int) mb.getSize());
        std::printf("state restore b2_mode=%.0f name=%s\n", sp->apvts.getRawParameterValue("b2_mode")->load(), sp->currentPresetName().toRawUTF8());
        list[0].deleteFile();
        sp->loadFactory(0);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(p->createEditor());
    ed->setSize(1200, 800);
    juce::Timer::callAfterDelay(1200, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); }); juce::MessageManager::getInstance()->runDispatchLoop();
    // BENCH: cost of full repaints per page
    {
        std::function<void(juce::Component*, bool)> show = [&](juce::Component* c, bool matter) {
            if (dynamic_cast<TimePage*>(c)) c->setVisible(! matter);
            if (dynamic_cast<MatterPage*>(c)) c->setVisible(matter);
            for (auto* ch : c->getChildren()) show(ch, matter); };
        for (int pg = 0; pg < 2; ++pg)
        {
            show(ed.get(), pg == 1);
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int k = 0; k < 10; ++k) ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            std::printf("BENCH page %d full repaint: %.1f ms\n", pg, (juce::Time::getMillisecondCounterHiRes() - t0) / 10.0);
        }
        show(ed.get(), false);
        // BENCH2: per component
        std::function<void(juce::Component*, int)> walk = [&](juce::Component* c, int depth) {
            if (c->isVisible() && c->getWidth() > 0 && depth <= 4) {
                auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int k = 0; k < 5; ++k) c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
                const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 5.0;
                if (ms > 1.5) std::printf("BENCH2 %*s%s %dx%d: %.1f ms\n", depth * 2, "", typeid(*c).name(), c->getWidth(), c->getHeight(), ms);
            }
            for (auto* ch : c->getChildren()) walk(ch, depth + 1); };
        walk(ed.get(), 0);
        show(ed.get(), true);
        walk(ed.get(), 0);
        show(ed.get(), false);
    }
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
