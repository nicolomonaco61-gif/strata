#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <map>

// ============================================================ look
namespace ui
{
const juce::Colour ink     { 0xff0A0A0A };   // black ink / ground
const juce::Colour cream   { 0xffEFE8D8 };   // paper
const juce::Colour dim     { 0xff8F887A };
const juce::Colour maroon  { 0xff6E0F12 };
const juce::Colour violet  { 0xff5A4BFF };
const juce::Colour lilac   { 0xffD9B8F0 };
const juce::Colour teal    { 0xff12827C };
const juce::Colour orange  { 0xffFF7A2F };
const juce::Colour red     { 0xffE8402A };
const juce::Colour yellow  { 0xffF2D24B };
const juce::Colour blue    { 0xff2F5BFF };

juce::Font display(float h);   // Inter Tight Black
juce::Font italic(float h);    // Inter Tight ExtraBold Italic
juce::Font bold(float h);      // Inter Tight Bold
juce::Font text(float h);      // Inter Medium
juce::Colour prism(float t);   // red -> orange -> yellow -> teal -> blue -> lilac
juce::Colour bandColour(int b);
}

class StrataLNF : public juce::LookAndFeel_V4
{
public:
    StrataLNF();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int, int) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return ui::bold(12.f); }
};

// ============================================================ widgets
// eclipse knob + caption + value (on dark or on paper)
class Knob : public juce::Component
{
public:
    Knob(juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& caption,
         std::function<juce::String(float)> fmt, bool onPaper, const juce::String& tip);
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider slider;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    juce::String caption;
    std::function<juce::String(float)> fmt;
    bool paper;
};

// a stepped value you drag up/down (or scroll); double-click = default
class DragValue : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragValue(juce::AudioProcessorValueTreeState&, std::function<juce::String()> paramId, std::function<juce::String(int)> fmt);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Font font = ui::italic(26.f);
    juce::Colour colour = ui::cream;
    juce::Justification just = juce::Justification::centredLeft;
    bool showArrows = true;
private:
    juce::RangedAudioParameter* param() const;
    int current() const;
    void setIndex(int);
    juce::AudioProcessorValueTreeState& st;
    std::function<juce::String()> pid;
    std::function<juce::String(int)> fmt;
    int startIdx = 0; float wheelAcc = 0.f; bool dragging = false;
};

// ============================================================ TIME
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
    void sortedX(float* xs) const;
    StrataProcessor& proc;
    std::array<float, StrataProcessor::kSpecBins> smooth {};
    int dragging = -1, frame = 0;
    juce::Rectangle<float> plot;
    juce::Image stip;
};

class BandColumn : public juce::Component
{
public:
    BandColumn(StrataProcessor&, int band);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void refresh();
    bool locked() const { return lockBtn.getToggleState(); }
    std::function<void(int)> onSelect;
    bool selected = false;
private:
    juce::String mainParam() const;
    StrataProcessor& proc;
    const int band;
    int boundMode = -1;
    juce::OwnedArray<juce::TextButton> modes;
    juce::Slider knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    DragValue value;
    std::unique_ptr<DragValue> rate;
    juce::TextButton muteBtn { "M" }, soloBtn { "S" }, lockBtn { "" }, revBtn { "rev" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt, soloAtt, revAtt;
    std::unique_ptr<DragValue> oct;
    juce::Rectangle<int> mapArea;
    juce::int64 lastHash = 0;
};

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
    juce::OwnedArray<BandColumn> columns;
    int sel = 1;
};

// ============================================================ MATTER
class Card : public juce::Component
{
public:
    Card(StrataProcessor&, const juce::String& title, const juce::String& layers, const juce::String& onId, float angleDeg, int seed);
    void paint(juce::Graphics&) override;
    bool isOn() const;
    StrataProcessor& proc;
    float angle;
protected:
    juce::Rectangle<int> body() const { return getLocalBounds().reduced(20).withTrimmedTop(50); }
    virtual void paintBody(juce::Graphics&) {}
    void setChoice(const juce::String& id, int v);
    juce::TextButton onBtn { "ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    juce::String title, layers, onId;
    int seed;
};

class MatterPage : public juce::Component
{
public:
    explicit MatterPage(StrataProcessor&);
    void resized() override;
    void paint(juce::Graphics&) override;
    void tick();
private:
    StrataProcessor& proc;
    juce::Slider faders[3];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> faderAtt[3];
    juce::TextButton dryBtn { "transienti dry" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dryAtt;
    juce::OwnedArray<Card> cards;
    juce::int64 lastHash = 0; int lastStep = -1; bool lastCon = false; float lastLvl = -200.f;
};

// cached fonts/images live only while an editor is open (see Assets in the .cpp)
namespace strata_assets { void ensure(); void release(); bool allocated(); }

// ============================================================ editor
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
        void mouseUp(const juce::MouseEvent&) override;
        StrataEditor& ed;
    };
    void timerCallback() override;
    void showPage(int);
    void stepPreset(int delta);
    void presetMenu();
    void savePresetDialog();

    StrataProcessor& proc;
    // first member built, last destroyed: creates the shared fonts/images before any
    // child uses them, and frees them after every child is gone (never at DLL unload)
    struct AssetsGuard { AssetsGuard() { strata_assets::ensure(); } ~AssetsGuard() { strata_assets::release(); } } assetsGuard;
    StrataLNF lnf;
    Content content { *this };
    juce::TooltipWindow tips { &content, 600 };
    juce::TextButton timeTab { "TIME" }, matterTab { "MATTER" };
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, diceBtn { "" };
    juce::TextButton quality[3];
    juce::TextButton deltaBtn { "solo effetto" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    std::unique_ptr<DragValue> cycle;
    std::unique_ptr<Knob> mixKnob, outKnob;
    TimePage timePage;
    MatterPage matterPage;
    int page = 0;
    juce::String lastHeader;
    juce::Rectangle<int> presetArea { 474, 26, 250, 38 };
    friend class Content;
};
