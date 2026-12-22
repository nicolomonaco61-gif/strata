#pragma once
#include "Graph.h"
#include "Presets.h"
class BriciolaEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit BriciolaEditor(BriciolaProcessor&); ~BriciolaEditor() override;
    void paint(juce::Graphics&) override {} void resized() override;
    void select(int point); void showKind(int kind); Graph& graphView() { return graph; }
private:
    static constexpr int kW = 1120, kH = 760;
    struct Page : juce::Component { juce::Image grain, name; std::vector<std::pair<juce::Rectangle<int>, juce::String>> heads; Page(); void paint(juce::Graphics&) override; } page; // laid out once at kW x kH, then scaled
    void timerCallback() override; void refresh(); void presetMenu(); void moveMenu(); void askSave(bool movement); void step(int d); void layout();
    BriciolaProcessor& proc; look::Theme theme; Graph graph; Steps steps; juce::TooltipWindow tips { this, 700 };
    juce::OwnedArray<Row> zone, tube, global; std::array<std::unique_ptr<Btn>, 5> tabs; Btn on { "Acceso" }, prev { "<" }, nextB { ">" }, preset { "Iniziale" }, movePreset { "Movimenti pronti" }, tabPos { "Posizione" }, tabSize { "Larghezza" }, less { "-" }, more { "+" }, reseed { "Nuova sequenza" }, random { "Random" }, randomAll { "Random tutti" };
    Row rate { look::u8("Velocità") }, irr { look::u8("Irregolarità") }; Switch rnd { "A tempo", "Casuale" }, smooth { "Netto", "Fluido" }, link { "Separati", "Link" }, sub { "Sub distorto", "Sub pulito" }, repeat { "Variabile", "Ripetibile" };
    juce::Label count; std::unique_ptr<juce::AlertWindow> ask; int point = 0, kind = 0; juce::Random dice;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BriciolaEditor)
};
