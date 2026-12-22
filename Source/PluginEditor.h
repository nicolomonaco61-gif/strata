#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ui
{
const juce::Colour ink     { 0xffEDE6D6 };
const juce::Colour ground  { 0xff0B0B0B };
const juce::Colour deep    { 0xff070707 };
const juce::Colour line    { 0xff2A2824 };
const juce::Colour line2   { 0xff3A3731 };
const juce::Colour muted   { 0xff9A9384 };
const juce::Colour selBg   { 0xff141311 };
const juce::Colour red     { 0xffFF3B1F };
const juce::Colour amber   { 0xffFFB000 };
const juce::Colour teal    { 0xff19C2B0 };
const juce::Colour blue    { 0xff3D5BFF };

juce::Font display(float h);   // Archivo condensed black
juce::Font bold(float h);      // Archivo semi-condensed bold
juce::Font mono(float h);
juce::Font monoSemi(float h);
}

class StrataLNF : public juce::LookAndFeel_V4
{
public:
    StrataLNF();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return ui::mono(11.f); }
};

// ------------------------------------------------------------------ spectrum
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView(StrataProcessor&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void tick();
    std::function<void(int)> onBandClicked;
    int selected = 1;
private:
    float freqToX(float f) const;
    float xToFreq(float x) const;
    int handleAt(juce::Point<float>) const;
    StrataProcessor& proc;
    std::array<float, StrataProcessor::kSpecBins> smooth {};
    int dragging = -1;
    juce::Rectangle<float> plot;
    juce::Image specImg;
    float phase = 0.f;
};

// ------------------------------------------------------------------ band panel
class BandPanel : public juce::Component
{
public:
    BandPanel(StrataProcessor&, int band);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void refresh();
    bool locked() const { return lockBtn.getToggleState(); }
    std::function<void(int)> onSelect;
    bool selected = false;
private:
    void bindKnob(int mode);
    juce::String valueText() const;
    juce::String hintText() const;
    StrataProcessor& proc;
    const int band;
    int boundMode = -1;
    juce::OwnedArray<juce::TextButton> chips;
    juce::Slider knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    juce::TextButton muteBtn { "MUTE" }, soloBtn { "SOLO" }, lockBtn { "LOCK" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt, soloAtt;
    juce::Rectangle<int> mapArea, valueArea;
};

// ------------------------------------------------------------------ pages
class TimePage : public juce::Component
{
public:
    explicit TimePage(StrataProcessor&);
    void resized() override;
    void paint(juce::Graphics&) override;
    void tick();
    std::array<bool, 5> locks() const;
private:
    void select(int b);
    StrataProcessor& proc;
    SpectrumView spectrum;
    juce::OwnedArray<BandPanel> panels;
};

// small knob with caption + value
class Knob : public juce::Component
{
public:
    Knob(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& caption,
         std::function<juce::String(float)> fmt);
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider slider;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    juce::String caption;
    std::function<juce::String(float)> fmt;
};

class KeysView : public juce::Component
{
public:
    explicit KeysView(StrataProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    StrataProcessor& proc;
};

class StepGrid : public juce::Component
{
public:
    explicit StepGrid(StrataProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    StrataProcessor& proc;
};

class MatterPage : public juce::Component
{
public:
    explicit MatterPage(StrataProcessor&);
    void resized() override;
    void paint(juce::Graphics&) override;
    void tick();
private:
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    juce::TextButton& power(const juce::String& id);
    void setChoice(const juce::String& id, int v);
    StrataProcessor& proc;
    juce::Slider faders[3];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> faderAtt[3];
    juce::TextButton dryBtn { "TRANSIENTI DRY" };
    std::unique_ptr<BA> dryAtt;
    juce::Rectangle<int> layerBox, tIntona, tMirror, tCasc, tDadi, tSuona;

    juce::OwnedArray<juce::TextButton> powers;
    juce::OwnedArray<BA> powerAtts;
    juce::StringArray powerIds;
    KeysView keys { proc };
    juce::OwnedArray<juce::TextButton> chordChips, dirChips, rateChips;
    StepGrid steps { proc };
    juce::TextButton diceBtn;
    std::unique_ptr<Knob> kStrength, kPivot, kMirMix, kCascMs, kCascFb, kCascMix, kChaos, kSuMix, kSuHits, kSuBands;
};

// ------------------------------------------------------------------ editor
class StrataEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StrataEditor(StrataProcessor&);
    ~StrataEditor() override;
    void paint(juce::Graphics&) override {}
    void resized() override;
private:
    class Content : public juce::Component
    {
    public:
        explicit Content(StrataEditor& e) : ed(e) {}
        void paint(juce::Graphics&) override;
        StrataEditor& ed;
    };
    void timerCallback() override;
    void showPage(int);
    void stepPreset(int delta);

    StrataProcessor& proc;
    StrataLNF lnf;
    Content content { *this };
    juce::TextButton timeTab { "TIME" }, matterTab { "MATTER" };
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, diceBtn { "" };
    juce::TextButton quality[3];
    juce::TextButton cycleBtn;
    juce::Slider mixKnob, outKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAtt, outAtt;
    TimePage timePage;
    MatterPage matterPage;
    int page = 0;
    friend class Content;
};
