#pragma once
#include "Graph.h"
#include "Presets.h"
// Still / Pattern / Random for one movement: writes the two parameters behind it.
struct ModePick : juce::Component {
    std::function<void(int)> onPick; int mode = 1; ModePick() { setWantsKeyboardFocus(true); setTitle("Fermo, Pattern o Random"); }
    void show(int m) { if (m != mode) { mode = m; repaint(); } } void mouseDown(const juce::MouseEvent& e) override { onPick(juce::jlimit(0, 2, e.x * 3 / getWidth())); }
    bool keyPressed(const juce::KeyPress& k) override { const int d = k == juce::KeyPress::rightKey ? 1 : k == juce::KeyPress::leftKey ? -1 : 0; if (d) onPick(juce::jlimit(0, 2, mode + d)); return d != 0; } void focusGained(FocusChangeType) override { repaint(); } void focusLost(FocusChangeType) override { repaint(); }
    void paint(juce::Graphics& g) override { auto r = getLocalBounds().toFloat().reduced(.5f); const float w = r.getWidth() / 3; g.setColour(look::ink); g.drawRoundedRectangle(r, r.getHeight() / 2, hasKeyboardFocus(true) ? 2.f : 1.f); const char* names[] { "Fermo", "Pattern", "Random" }; g.setFont(look::font(16)); for (int i = 0; i < 3; ++i) { auto c = r.withWidth(w).translated(w * (float) i, 0); g.setColour(look::ink); if (i == mode) { g.fillRoundedRectangle(c, r.getHeight() / 2); g.setColour(look::light); } g.drawText(names[i], c, juce::Justification::centred); } }
};
class BriciolaEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit BriciolaEditor(BriciolaProcessor&); ~BriciolaEditor() override;
    void paint(juce::Graphics&) override {} void resized() override;
    void select(int point); juce::Slider* row(const juce::String& name) { for (auto* a : { &main, &deep }) for (auto* r : *a) if (r->label == name) return r; return nullptr; } void advanced(bool); Graph& graphView() { return graph; }
    static constexpr int kW = 1120, kH = 780;
private:
    struct Page : juce::Component { juce::Image grain, name; std::vector<std::tuple<juce::Rectangle<int>, juce::String, bool>> heads; Page(); void paint(juce::Graphics&) override; } page; // laid out once, then scaled
    struct Lane { Lane(BriciolaProcessor& p, int k) : steps(p, k), base(k ? "Larghezza" : "Frequenza"), reach(k ? "Quanto varia" : "Quanto si sposta") {} ModePick mode; Steps steps; Switch smooth { "Scatti", "Fluido" }; Row rate { look::u8("Velocità") }, base, reach; Btn count { "8 passi" }, shuffle { "Rimescola" }; };
    void timerCallback() override { refresh(); } void refresh(); void presetMenu(); void moveMenu(); void askSave(bool movement); void step(int d); void layout(); void changed(); void together(Row&, const juce::String& id); void give(int i, const juce::String& id, float v);
    BriciolaProcessor& proc; look::Theme theme; Graph graph; std::array<std::unique_ptr<Lane>, 2> lanes; juce::TooltipWindow tips { this, 600 };
    juce::OwnedArray<Row> main, mainAll, deep, deepAll; std::array<std::unique_ptr<Btn>, 5> dots; Btn plus { "Aggiungi" }, minus { "Togli" }, prev { "<" }, nextB { ">" }, preset { "Iniziale" }, movePreset { "Movimenti pronti" }, shuffleAll { "Rimescola tutto" }, more { "Avanzate" }, everyone { "Tutti insieme" }, reseed { "Nuova sequenza" }; Switch sub { "Sub distorto", "Sub pulito" }, repeat { "Variabile", "Ripetibile" };
    juce::Label howMany; std::unique_ptr<juce::AlertWindow> ask; int point = 0; bool open = false; juce::Random dice;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BriciolaEditor)
};
