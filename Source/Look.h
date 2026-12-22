#pragma once
#include <BinaryData.h>
#include "PluginProcessor.h"
// Photocopy look: cold grey paper, charcoal field, one sky-blue light.
namespace look {
const juce::Colour paper { 0xffd9dcdd }, ink { 0xff222226 }, faded { 0xff5d6066 }, rule { 0xffb3b7ba }, sky { 0xff74aaf0 }, light { 0xfff4f7fb };
inline juce::Font font(float h) { static auto t = juce::Typeface::createSystemTypefaceFor(BinaryData::Label_ttf, BinaryData::Label_ttfSize); return juce::Font(juce::FontOptions(t).withHeight(h)); }
inline juce::Font mark(float h) { static auto t = juce::Typeface::createSystemTypefaceFor(BinaryData::Mark_ttf, BinaryData::Mark_ttfSize); return juce::Font(juce::FontOptions(t).withHeight(h)); }
inline juce::String u8(const char* s) { return juce::String(juce::CharPointer_UTF8(s)); }
// Lettering that melts together: draw, blur, then harden the edge again.
inline juce::Image melted(const juce::String& text, float height, int w, int h, float blur) {
    const int up = 3; juce::Image im(juce::Image::SingleChannel, w * up, h * up, true);
    { juce::Graphics g(im); g.setColour(juce::Colours::white); g.setFont(mark(height * up)); g.drawText(text, im.getBounds().reduced(4 * up, 0), juce::Justification::centredLeft, false); }
    std::vector<float> a((size_t) (w * h * up * up)), b(a.size()); const int W = w * up, H = h * up, r = juce::roundToInt(blur * up);
    { juce::Image::BitmapData d(im, juce::Image::BitmapData::readOnly); for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) a[(size_t) (y * W + x)] = *d.getPixelPointer(x, y) / 255.f; }
    for (int pass = 0; pass < 3; ++pass) { for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { float s = 0; for (int k = -r; k <= r; ++k) s += a[(size_t) (y * W + juce::jlimit(0, W - 1, x + k))]; b[(size_t) (y * W + x)] = s / float(2 * r + 1); }
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { float s = 0; for (int k = -r; k <= r; ++k) s += b[(size_t) (juce::jlimit(0, H - 1, y + k) * W + x)]; a[(size_t) (y * W + x)] = s / float(2 * r + 1); } }
    juce::Image out(juce::Image::ARGB, W, H, true); juce::Image::BitmapData d(out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) d.setPixelColour(x, y, ink.withAlpha(juce::jlimit(0.f, 1.f, (a[(size_t) (y * W + x)] - 0.44f) * 9)));
    return out; }
struct Theme : juce::LookAndFeel_V4 {
    Theme() { setColour(juce::PopupMenu::backgroundColourId, paper); setColour(juce::PopupMenu::textColourId, ink); setColour(juce::PopupMenu::headerTextColourId, faded); setColour(juce::PopupMenu::highlightedBackgroundColourId, ink); setColour(juce::PopupMenu::highlightedTextColourId, light);
        setColour(juce::AlertWindow::backgroundColourId, paper); setColour(juce::AlertWindow::textColourId, ink); setColour(juce::AlertWindow::outlineColourId, ink); setColour(juce::TextEditor::backgroundColourId, light); setColour(juce::TextEditor::textColourId, ink); setColour(juce::TextEditor::outlineColourId, ink); setColour(juce::TextEditor::highlightColourId, sky); setColour(juce::TextEditor::highlightedTextColourId, ink); setColour(juce::CaretComponent::caretColourId, ink);
        setColour(juce::TextButton::buttonColourId, ink); setColour(juce::TextButton::textColourOffId, light); }
    juce::Font getPopupMenuFont() override { return font(16); } juce::Font getAlertWindowTitleFont() override { return font(19); } juce::Font getAlertWindowMessageFont() override { return font(16); } juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(16); }
};
}
// One row: name, value, and a line of ink. Drag anywhere on it; double-click resets.
struct Row : juce::Slider {
    juce::String label; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link;
    std::function<void(double, double)> byHand; double last = 0; bool hand = false; struct Hand { bool& h; explicit Hand(bool& b) : h(b) { h = true; } ~Hand() { h = false; } };
    void valueChanged() override { const double v = getValue(), was = last; last = v; if (hand && byHand && v != was) byHand(was, v); }
    void mouseDrag(const juce::MouseEvent& e) override { Hand h(hand); juce::Slider::mouseDrag(e); } void mouseDoubleClick(const juce::MouseEvent& e) override { Hand h(hand); juce::Slider::mouseDoubleClick(e); } void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override { Hand h(hand); juce::Slider::mouseWheelMove(e, d); }
    explicit Row(const juce::String& l) : juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::NoTextBox), label(l) { setSliderSnapsToMousePosition(false); setMouseDragSensitivity(220); setTitle(l); setWantsKeyboardFocus(true); }
    void bind(juce::AudioProcessorValueTreeState& s, const juce::String& id) { link.reset(); link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, *this); last = getValue(); repaint(); }
    void focusGained(FocusChangeType t) override { juce::Slider::focusGained(t); repaint(); } void focusLost(FocusChangeType t) override { juce::Slider::focusLost(t); repaint(); } void mouseEnter(const juce::MouseEvent& e) override { juce::Slider::mouseEnter(e); repaint(); } void mouseExit(const juce::MouseEvent& e) override { juce::Slider::mouseExit(e); repaint(); }
    bool keyPressed(const juce::KeyPress& k) override { const int d = k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey ? 1 : k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey ? -1 : 0; if (! d) return false; const double st = getInterval() > 0 ? getInterval() / (getMaximum() - getMinimum()) : 0.02; Hand h(hand); setValue(proportionOfLengthToValue(juce::jlimit(0., 1., valueToProportionOfLength(getValue()) + d * st)), juce::sendNotificationSync); return true; }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); const bool hot = isMouseOverOrDragging() || hasKeyboardFocus(false); g.setOpacity(isEnabled() ? 1.f : 0.35f); const float a = isEnabled() ? 1.f : 0.35f;
        g.setFont(look::font(16)); g.setColour(look::ink.withMultipliedAlpha(a)); auto t = r.removeFromTop(20); g.drawText(getTextFromValue(getValue()), t, juce::Justification::centredRight); g.setColour((hot ? look::ink : look::faded).withMultipliedAlpha(a)); g.drawText(label, t, juce::Justification::centredLeft);
        const float y = r.getY() + 4.5f, w = r.getWidth(), x = w * (float) valueToProportionOfLength(getValue()), zero = getMinimum() < 0 && getMaximum() > 0 ? w * (float) valueToProportionOfLength(0) : 0;
        g.setColour(look::rule.withMultipliedAlpha(a)); g.fillRect(0.f, y - .5f, w, 1.f); g.setColour(look::ink.withMultipliedAlpha(a)); const float l = std::min(zero, x), e = std::max(zero, x); g.fillRoundedRectangle(l, y - 1.75f, e - l, 3.5f, 1.75f); const float d = hot ? 10.f : 8.f; g.fillEllipse(juce::jlimit(0.f, w - d, x - d / 2), y - d / 2, d, d); }
};
// Two-way choice bound to an on/off parameter.
struct Switch : juce::Component {
    juce::String off, on; std::unique_ptr<juce::ParameterAttachment> link; bool state = false; std::function<void()> changed; std::function<void(bool)> byHand;
    Switch(const juce::String& a, const juce::String& b) : off(a), on(b) { setWantsKeyboardFocus(true); setTitle(a + " / " + b); }
    void bind(juce::AudioProcessorValueTreeState& s, const juce::String& id) { link.reset(); link = std::make_unique<juce::ParameterAttachment>(*s.getParameter(id), [this](float v) { state = v > 0.5f; repaint(); if (changed) changed(); }); link->sendInitialUpdate(); }
    void flip(bool v) { if (link && isEnabled()) { link->setValueAsCompleteGesture(v ? 1.f : 0.f); if (byHand) byHand(v); } }
    void mouseDown(const juce::MouseEvent& e) override { flip(e.x > getWidth() / 2); } bool keyPressed(const juce::KeyPress& k) override { if (k != juce::KeyPress::spaceKey && k != juce::KeyPress::returnKey) return false; flip(! state); return true; }
    void focusGained(FocusChangeType) override { repaint(); } void focusLost(FocusChangeType) override { repaint(); }
    void paint(juce::Graphics& g) override { const float a = isEnabled() ? 1.f : .35f; auto r = getLocalBounds().toFloat().reduced(.5f); g.setColour(look::ink.withAlpha(a)); g.drawRoundedRectangle(r, r.getHeight() / 2, hasKeyboardFocus(true) ? 2.f : 1.f); auto l = r.removeFromLeft(r.getWidth() / 2); g.fillRoundedRectangle(state ? r : l, r.getHeight() / 2);
        g.setFont(look::font(16)); g.setColour((state ? look::ink : look::light).withAlpha(a)); g.drawText(off, l, juce::Justification::centred); g.setColour((state ? look::light : look::ink).withAlpha(a)); g.drawText(on, r, juce::Justification::centred); }
};
struct Btn : juce::Button {
    bool solid = false; explicit Btn(const juce::String& t) : juce::Button(t) { setButtonText(t); }
    void paintButton(juce::Graphics& g, bool over, bool) override { auto r = getLocalBounds().toFloat().reduced(.5f); const bool f = solid || over || getToggleState(); g.setColour(look::ink); if (f) g.fillRoundedRectangle(r, r.getHeight() / 2); else g.drawRoundedRectangle(r, r.getHeight() / 2, hasKeyboardFocus(true) ? 2.f : 1.f); g.setColour(f ? look::light : look::ink); g.setFont(look::font(16)); g.drawText(getButtonText(), r, juce::Justification::centred); }
};
