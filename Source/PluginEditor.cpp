#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

// ================================================================== fonts
namespace
{
Typeface::Ptr tf(const char* data, int size) { return Typeface::createSystemTypefaceFor(data, (size_t) size); }
Typeface::Ptr tfDisplay() { static auto t = tf(BinaryData::ArchivoCondBlack_ttf, BinaryData::ArchivoCondBlack_ttfSize); return t; }
Typeface::Ptr tfBold()    { static auto t = tf(BinaryData::ArchivoSemiCondBold_ttf, BinaryData::ArchivoSemiCondBold_ttfSize); return t; }
Typeface::Ptr tfMono()    { static auto t = tf(BinaryData::JBMono_ttf, BinaryData::JBMono_ttfSize); return t; }
Typeface::Ptr tfMonoS()   { static auto t = tf(BinaryData::JBMonoSemi_ttf, BinaryData::JBMonoSemi_ttfSize); return t; }

Image makeDots(int w, int h, float spacing, float radius, bool fade)
{
    Image img(Image::ARGB, jmax(1, w), jmax(1, h), true);
    Graphics g(img);
    for (float y = spacing * 0.5f; y < (float) h; y += spacing)
    {
        const float a = fade ? jmap(y / (float) h, 1.0f, 0.18f) : 1.0f;
        g.setColour(ui::ink.withAlpha(a));
        for (float x = spacing * 0.5f; x < (float) w; x += spacing)
            g.fillEllipse(x - radius, y - radius, radius * 2, radius * 2);
    }
    return img;
}

Image makeGrain(int w, int h)
{
    Image img(Image::ARGB, w, h, true);
    Random r(7);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img.setPixelAt(x, y, ui::ink.withAlpha(r.nextFloat() * 0.10f));
    return img;
}

const Image& tileDots() { static Image i = makeDots(5, 5, 5.f, 1.25f, false); return i; }

String hzLabel(float f)
{
    if (f < 1000.f) return String((int) std::round(f));
    return String(f / 1000.f, f < 10000.f ? 1 : 0) + "k";
}

void drawDice(Graphics& g, Rectangle<float> r, Colour c)
{
    r = r.withSizeKeepingCentre(20, 20);
    g.setColour(c); g.drawRoundedRectangle(r, 3.f, 1.6f);
    const auto cc = r.getCentre();
    for (auto off : { Point<float>(-5, -5), Point<float>(0, 0), Point<float>(5, 5) })
        g.fillEllipse(cc.x + off.x - 1.4f, cc.y + off.y - 1.4f, 2.8f, 2.8f);
}

void drawLock(Graphics& g, Rectangle<float> r, Colour c)
{
    r = r.withSizeKeepingCentre(12, 14);
    g.setColour(c);
    g.drawRect(r.removeFromBottom(8.f), 1.6f);
    Path p; p.addCentredArc(r.getCentreX(), r.getBottom(), 3.6f, 4.6f, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    g.strokePath(p, PathStrokeType(1.6f));
}
}

Font ui::display(float h)  { return Font(FontOptions(tfDisplay()).withHeight(h)); }
Font ui::bold(float h)     { return Font(FontOptions(tfBold()).withHeight(h)); }
Font ui::mono(float h)     { return Font(FontOptions(tfMono()).withHeight(h)); }
Font ui::monoSemi(float h) { return Font(FontOptions(tfMonoS()).withHeight(h)); }

// ================================================================== look and feel
StrataLNF::StrataLNF()
{
    setColour(ResizableWindow::backgroundColourId, ui::ground);
    setColour(TextButton::textColourOffId, ui::muted);
    setColour(TextButton::textColourOnId, ui::ground);
}

void StrataLNF::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    const bool solid = (bool) b.getProperties().getWithDefault("solid", false);
    if (on || solid) { g.setColour(ui::ink); g.fillRect(r); }
    else
    {
        g.setColour(over ? ui::selBg : ui::ground); g.fillRect(r);
        g.setColour(down ? ui::ink : ui::line2); g.drawRect(r, 1.f);
    }
    const auto icon = b.getProperties().getWithDefault("icon", "").toString();
    const Colour ic = (on || solid) ? ui::ground : (over ? ui::ink : ui::muted);
    if (icon == "dice") drawDice(g, r, (on || solid) ? ui::ground : ui::ink);
    if (icon == "lock") drawLock(g, r, ic);
}

void StrataLNF::drawButtonText(Graphics& g, TextButton& b, bool over, bool)
{
    if (b.getProperties().getWithDefault("icon", "").toString().isNotEmpty()) return;
    const bool on = b.getToggleState() || (bool) b.getProperties().getWithDefault("solid", false);
    const bool tab = (bool) b.getProperties().getWithDefault("tab", false);
    g.setFont(tab ? ui::bold(16.f) : ui::mono((float) b.getProperties().getWithDefault("fs", 10.5)));
    g.setColour(on ? ui::ground : (over ? ui::ink : (tab ? ui::ink : ui::muted)));
    auto text = b.getButtonText();
    if (tab) { String spaced; for (auto c : text) { spaced << String::charToString(c) << " "; } text = spaced.trim(); }
    g.drawText(text, b.getLocalBounds(), Justification::centred, false);
}

void StrataLNF::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider&)
{
    auto r = Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.f);
    const float rad = jmin(r.getWidth(), r.getHeight()) * 0.5f - 2.f;
    const auto c = r.getCentre();
    const float a0 = MathConstants<float>::pi * 1.25f, span = MathConstants<float>::pi * 1.5f;
    Path track; track.addCentredArc(c.x, c.y, rad, rad, 0, -a0 + MathConstants<float>::pi, -a0 + MathConstants<float>::pi + span, true);
    g.setColour(ui::line); g.strokePath(track, PathStrokeType(4.f));
    Path val; val.addCentredArc(c.x, c.y, rad, rad, 0, -a0 + MathConstants<float>::pi, -a0 + MathConstants<float>::pi + span * pos, true);
    g.setColour(ui::ink); g.strokePath(val, PathStrokeType(4.f));
}

void StrataLNF::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                 Slider::SliderStyle, Slider&)
{
    auto box = Rectangle<float>((float) x, (float) y, (float) w, (float) h);
    auto inner = box.withSizeKeepingCentre(44.f, box.getHeight());
    g.setColour(ui::deep); g.fillRect(inner);
    g.setColour(ui::line2); g.drawRect(inner, 1.f);
    auto fill = inner.reduced(3.f).withTop(pos);
    if (fill.getHeight() > 0)
    {
        g.setFillType(FillType(tileDots(), AffineTransform()));
        g.fillRect(fill.toNearestInt());
    }
    g.setColour(ui::ink);
    g.fillRect(inner.getX() - 6.f, pos - 3.f, inner.getWidth() + 12.f, 6.f);
}

// ================================================================== spectrum
SpectrumView::SpectrumView(StrataProcessor& p) : proc(p)
{
    smooth.fill(-120.f);
}

float SpectrumView::freqToX(float f) const
{
    return plot.getX() + plot.getWidth() * (std::log10(jlimit(20.f, 20000.f, f)) - std::log10(20.f)) / 3.f;
}
float SpectrumView::xToFreq(float x) const
{
    return 20.f * std::pow(10.f, 3.f * (x - plot.getX()) / plot.getWidth());
}

void SpectrumView::tick()
{
    for (int i = 0; i < StrataProcessor::kSpecBins; ++i)
    {
        const float v = proc.spectrum[(size_t) i].load();
        smooth[(size_t) i] = v > smooth[(size_t) i] ? v : smooth[(size_t) i] - 1.2f;
    }
    repaint();
}

void SpectrumView::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(ui::deep); g.fillRect(b);
    g.setColour(ui::line); g.drawRect(b, 1.f);
    plot = b.reduced(1.f).withTrimmedBottom(28.f);

    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
    float edges[6] = { plot.getX(), freqToX(xs[0]), freqToX(xs[1]), freqToX(xs[2]), freqToX(xs[3]), plot.getRight() };

    // selected band
    g.setColour(ui::ink.withAlpha(0.07f));
    g.fillRect(Rectangle<float>(edges[selected], plot.getY(), edges[selected + 1] - edges[selected], plot.getHeight()));

    // spectrum shape
    Path area, curve;
    const int n = StrataProcessor::kSpecBins;
    auto yFor = [&](float db) { return plot.getBottom() - plot.getHeight() * 0.92f * jlimit(0.f, 1.f, (db + 96.f) / 96.f); };
    area.startNewSubPath(plot.getX(), plot.getBottom());
    for (int i = 0; i < n; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (i + 0.5f) / n;
        float db = smooth[(size_t) i];
        if (i > 0 && i < n - 1) db = (smooth[(size_t) i - 1] + 2 * db + smooth[(size_t) i + 1]) * 0.25f;
        const float y = yFor(db);
        area.lineTo(x, y);
        if (i == 0) curve.startNewSubPath(x, y - 10.f); else curve.lineTo(x, y - 10.f);
    }
    area.lineTo(plot.getRight(), plot.getBottom()); area.closeSubPath();

    static Image dots, grain;
    if (dots.getWidth() != (int) plot.getWidth() || dots.getHeight() != (int) plot.getHeight())
    {
        dots = makeDots((int) plot.getWidth(), (int) plot.getHeight(), 6.f, 1.7f, true);
        grain = makeGrain((int) plot.getWidth(), (int) plot.getHeight());
    }
    {
        Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(area);
        g.setOpacity(1.f);
        g.drawImageAt(dots, (int) plot.getX(), (int) plot.getY());
    }
    ColourGradient grad(ui::red, plot.getX(), 0, ui::blue, plot.getRight(), 0, false);
    grad.addColour(0.35, ui::amber); grad.addColour(0.65, ui::teal);
    g.setGradientFill(grad);
    g.strokePath(curve.createPathWithRoundedCorners(6.f), PathStrokeType(2.f));
    g.setOpacity(1.f);
    g.drawImageAt(grain, (int) plot.getX(), (int) plot.getY());

    // dividers
    for (int i = 1; i <= 4; ++i)
    {
        const float x = edges[i];
        g.setColour(ui::ink.withAlpha(0.6f));
        const float dash[] = { 2.f, 4.f };
        g.drawDashedLine(Line<float>(x, plot.getY(), x, plot.getBottom()), dash, 2, 1.f);
        g.setColour(dragging == i - 1 ? ui::amber : ui::ink);
        g.fillRect(x - 6.f, plot.getCentreY() - 18.f, 12.f, 36.f);
    }

    // labels
    g.setFont(ui::mono(11.f)); g.setColour(ui::muted);
    g.drawText("TRASCINA I DIVISORI  -  5 FASCE", plot.reduced(14.f, 12.f).toNearestInt(), Justification::topLeft);
    const float freqs[] = { 20, 100, 500, 1000, 5000, 10000 };
    for (auto f : freqs)
        g.drawText(f >= 1000 ? String((int) f / 1000) + "k" : String((int) f),
                   Rectangle<float>(freqToX(f) + 6.f, plot.getBottom() + 6.f, 60.f, 16.f).toNearestInt(), Justification::left);
    g.drawText("20k Hz", Rectangle<float>(plot.getRight() - 66.f, plot.getBottom() + 6.f, 60.f, 16.f).toNearestInt(), Justification::right);
}

int SpectrumView::handleAt(Point<float> p) const
{
    for (int i = 0; i < 4; ++i)
    {
        const float x = freqToX(proc.apvts.getRawParameterValue(ids::xover(i))->load());
        if (std::abs(p.x - x) < 10.f && plot.contains(p)) return i;
    }
    return -1;
}

void SpectrumView::mouseMove(const MouseEvent& e)
{
    setMouseCursor(handleAt(e.position) >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void SpectrumView::mouseDown(const MouseEvent& e)
{
    dragging = handleAt(e.position);
    if (dragging >= 0)
    {
        if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->beginChangeGesture();
        return;
    }
    const float f = xToFreq(e.position.x);
    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
    int b = 0; while (b < 4 && f >= xs[b]) ++b;
    if (onBandClicked) onBandClicked(b);
}

void SpectrumView::mouseDrag(const MouseEvent& e)
{
    if (dragging < 0) return;
    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    const float lo = dragging > 0 ? xs[dragging - 1] * 1.15f : 40.f;
    const float hi = dragging < 3 ? xs[dragging + 1] / 1.15f : 18000.f;
    const float f = jlimit(lo, hi, xToFreq(e.position.x));
    if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->setValueNotifyingHost(prm->convertTo0to1(f));
    repaint();
}

void SpectrumView::mouseUp(const MouseEvent&)
{
    if (dragging >= 0)
        if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->endChangeGesture();
    dragging = -1;
}

// ================================================================== band panel
BandPanel::BandPanel(StrataProcessor& p, int b) : proc(p), band(b)
{
    const auto names = labels::modeShort();
    for (int m = 0; m < strata::NumModes; ++m)
    {
        auto* c = chips.add(new TextButton(names[m]));
        c->getProperties().set("fs", 10.0);
        c->onClick = [this, m]
        {
            if (auto* prm = proc.apvts.getParameter(ids::band(band, "mode"))) prm->setValueNotifyingHost(prm->convertTo0to1((float) m));
            if (onSelect) onSelect(band);
        };
        addAndMakeVisible(c);
    }
    knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    knob.onDragStart = [this] { if (onSelect) onSelect(band); };
    addAndMakeVisible(knob);
    for (auto* btn : { &muteBtn, &soloBtn, &lockBtn }) { btn->setClickingTogglesState(true); addAndMakeVisible(btn); }
    lockBtn.getProperties().set("icon", "lock");
    lockBtn.setTooltip("Blocca la fascia quando tiri i dadi");
    muteAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::band(band, "mute"), muteBtn);
    soloAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::band(band, "solo"), soloBtn);
    refresh();
}

void BandPanel::bindKnob(int mode)
{
    knobAtt.reset();
    const char* id = "speed";
    switch (mode)
    {
        case strata::Layers:  id = "offset"; break;
        case strata::Slicer:  id = "pattern"; break;
        case strata::Stutter: id = "stutter"; break;
        case strata::Scratch: id = "scrDepth"; break;
        default: break;
    }
    knobAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::band(band, id), knob);
    boundMode = mode;
}

void BandPanel::refresh()
{
    const int mode = (int) proc.apvts.getRawParameterValue(ids::band(band, "mode"))->load();
    if (mode != boundMode) bindKnob(mode);
    for (int m = 0; m < chips.size(); ++m) chips[m]->setToggleState(m == mode, dontSendNotification);
    repaint();
}

String BandPanel::valueText() const
{
    auto v = [this](const char* n) { return proc.apvts.getRawParameterValue(ids::band(band, n))->load(); };
    switch ((int) v("mode"))
    {
        case strata::Speed:   { const float s = v("speed"); return String::fromUTF8("×") + String(s, 2); }
        case strata::Layers:  return "+" + String((int) v("offset")) + "/8";
        case strata::Slicer:  return labels::patterns()[(int) v("pattern")];
        case strata::Stutter: return labels::stutters()[(int) v("stutter")];
        case strata::Scratch: return labels::scratches()[(int) v("scrRate")] + String::fromUTF8(" · ") + String((int) v("scrDepth")) + "ms";
        default: return {};
    }
}

String BandPanel::hintText() const
{
    switch ((int) proc.apvts.getRawParameterValue(ids::band(band, "mode"))->load())
    {
        case strata::Speed:   return String::fromUTF8("velocità di lettura");
        case strata::Layers:  return "ritardo a griglia";
        case strata::Slicer:  return "ordine delle fette";
        case strata::Stutter: return "lunghezza ripetizione";
        case strata::Scratch: return String::fromUTF8("clicca: velocità");
        default: return {};
    }
}

void BandPanel::resized()
{
    auto r = getLocalBounds().reduced(12);
    r.removeFromTop(30);
    r.removeFromTop(8);
    // chips flow
    int x = r.getX(), y = r.getY();
    for (auto* c : chips)
    {
        const int w = (int) ui::mono(10.f).getStringWidthFloat(c->getButtonText()) + 14;
        if (x + w > r.getRight()) { x = r.getX(); y += 30; }
        c->setBounds(x, y, w, 26);
        x += w + 4;
    }
    r.setTop(y + 26 + 12);
    mapArea = r.removeFromTop(64);
    r.removeFromTop(12);
    auto valueRow = r.removeFromTop(46);
    knob.setBounds(valueRow.removeFromRight(46));
    valueArea = valueRow;
    r.removeFromTop(12);
    auto btns = r.removeFromTop(28);
    const int bw = (btns.getWidth() - 8) / 3;
    muteBtn.setBounds(btns.removeFromLeft(bw)); btns.removeFromLeft(4);
    soloBtn.setBounds(btns.removeFromLeft(bw)); btns.removeFromLeft(4);
    lockBtn.setBounds(btns);
}

void BandPanel::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(selected ? ui::selBg : ui::ground); g.fillRect(b);
    g.setColour(selected ? ui::ink : ui::line); g.drawRect(b, 1.f);

    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
    const float lo = band == 0 ? 20.f : xs[band - 1], hi = band == 4 ? 20000.f : xs[band];
    auto top = getLocalBounds().reduced(12).removeFromTop(30);
    g.setColour(ui::ink); g.setFont(ui::display(26.f));
    g.drawText("B" + String(band + 1), top, Justification::centredLeft);
    g.setColour(ui::muted); g.setFont(ui::mono(11.f));
    g.drawText(hzLabel(lo) + String::fromUTF8("–") + hzLabel(hi) + " Hz", top, Justification::centredRight);

    // playhead map: where this band reads during one bar
    strata::Settings s;
    auto v = [this](const char* n) { return proc.apvts.getRawParameterValue(ids::band(band, n))->load(); };
    auto& bs = s.band[0];
    bs.mode = (int) v("mode"); bs.speed = v("speed"); bs.offsetEighths = (int) v("offset");
    bs.pattern = (int) v("pattern"); bs.stutterIdx = (int) v("stutter"); bs.scratchIdx = (int) v("scrRate");
    bs.scratchDepthMs = v("scrDepth");
    const int cyc[4] = { 1, 2, 4, 8 };
    s.cycleBars = cyc[jlimit(0, 3, (int) proc.apvts.getRawParameterValue(ids::cycle)->load())];
    const double bpm = proc.hostBpm.load(), bar = 4.0, t0 = 64.0;
    const int steps = 16;
    const float gap = 3.f, bw = ((float) mapArea.getWidth() - gap * (steps - 1)) / steps;
    g.setFillType(FillType(tileDots(), AffineTransform()));
    double srcs[16], mn = 1e9, mx = -1e9;
    for (int i = 0; i < steps; ++i)
    {
        const double t = t0 + (i + 0.5) * bar / steps;
        srcs[i] = strata::sourcePosition(bs, s, t, bpm) - t0;
        mn = std::min(mn, srcs[i]); mx = std::max(mx, srcs[i]);
    }
    mn = std::min(mn, -0.25); mx = std::max(mx, mn + bar * 0.5);
    for (int i = 0; i < steps; ++i)
    {
        const float rel = (float) jlimit(0.06, 1.0, 0.1 + 0.9 * (srcs[i] - mn) / (mx - mn));
        const float h = rel * (float) mapArea.getHeight();
        g.fillRect(Rectangle<float>((float) mapArea.getX() + i * (bw + gap), (float) mapArea.getBottom() - h, bw, h).toNearestInt());
    }
    g.setColour(ui::line2);
    g.fillRect((float) mapArea.getX(), (float) mapArea.getBottom(), (float) mapArea.getWidth(), 1.f);

    g.setColour(ui::ink); g.setFont(ui::monoSemi(20.f));
    g.drawText(valueText(), valueArea.withTrimmedBottom(16), Justification::bottomLeft, true);
    g.setColour(ui::muted); g.setFont(ui::mono(10.f));
    g.drawText(hintText(), valueArea.withTrimmedTop(30), Justification::topLeft, true);
}

void BandPanel::mouseUp(const MouseEvent& e)
{
    if (onSelect) onSelect(band);
    if (valueArea.contains(e.getPosition()) &&
        (int) proc.apvts.getRawParameterValue(ids::band(band, "mode"))->load() == strata::Scratch)
    {
        auto* prm = proc.apvts.getParameter(ids::band(band, "scrRate"));
        const int cur = (int) proc.apvts.getRawParameterValue(ids::band(band, "scrRate"))->load();
        prm->setValueNotifyingHost(prm->convertTo0to1((float) ((cur + 1) % 5)));
    }
}

// ================================================================== pages
TimePage::TimePage(StrataProcessor& p) : proc(p), spectrum(p)
{
    addAndMakeVisible(spectrum);
    spectrum.onBandClicked = [this](int b) { select(b); };
    for (int b = 0; b < 5; ++b)
    {
        auto* pn = panels.add(new BandPanel(p, b));
        pn->onSelect = [this](int bb) { select(bb); };
        addAndMakeVisible(pn);
    }
    select(1);
}

void TimePage::select(int b)
{
    spectrum.selected = b;
    for (int i = 0; i < panels.size(); ++i) { panels[i]->selected = (i == b); panels[i]->repaint(); }
    spectrum.repaint();
}

void TimePage::resized()
{
    spectrum.setBounds(24, 16, 1152, 330);
    const int w = (1152 - 32) / 5;
    for (int b = 0; b < 5; ++b) panels[b]->setBounds(24 + b * (w + 8), 358, w, 310);
}

void TimePage::paint(Graphics&) {}
void TimePage::tick() { spectrum.tick(); for (auto* pn : panels) pn->refresh(); }
std::array<bool, 5> TimePage::locks() const { std::array<bool, 5> l {}; for (int i = 0; i < 5; ++i) l[(size_t) i] = panels[i]->locked(); return l; }

MatterPage::MatterPage(StrataProcessor& p) : proc(p)
{
    const char* idsL[3] = { ids::gT, ids::gN, ids::gX };
    for (int i = 0; i < 3; ++i)
    {
        faders[i].setSliderStyle(Slider::LinearVertical);
        faders[i].setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(faders[i]);
        faderAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, idsL[i], faders[i]);
        faders[i].onValueChange = [this] { repaint(); };
    }
    dryBtn.setClickingTogglesState(true);
    addAndMakeVisible(dryBtn);
    dryAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::transDry, dryBtn);
}

void MatterPage::resized()
{
    layerBox = { 24, 16, 300, 648 };
    rack = { 340, 16, 836, 648 };
    const int colW = (300 - 32 - 20) / 3;
    for (int i = 0; i < 3; ++i)
        faders[i].setBounds(layerBox.getX() + 16 + i * (colW + 10), 150, colW, 380);
    dryBtn.setBounds(layerBox.getX() + 16, 588, 268, 32);
}

void MatterPage::paint(Graphics& g)
{
    g.setColour(ui::line); g.drawRect(layerBox.toFloat(), 1.f);
    auto r = layerBox.reduced(16);
    g.setColour(ui::ink); g.setFont(ui::display(30.f));
    g.drawText("STRATI", r.removeFromTop(34), Justification::topLeft);
    g.setColour(ui::muted); g.setFont(ui::mono(11.f));
    g.drawFittedText("Il suono diviso in tre materie.\nI transienti dry saltano il motore TIME.", r.removeFromTop(40), Justification::topLeft, 3);
    const char* k[3] = { "T", "N", "X" };
    const char* nm[3] = { "TONALE", "RUMORE", "TRANSIENTI" };
    for (int i = 0; i < 3; ++i)
    {
        auto f = faders[i].getBounds();
        g.setColour(ui::ink); g.setFont(ui::display(26.f));
        g.drawText(k[i], f.getX(), 104, f.getWidth(), 26, Justification::centred);
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        g.drawText(nm[i], f.getX() - 6, 130, f.getWidth() + 12, 14, Justification::centred);
        const float db = (float) faders[i].getValue();
        g.setColour(ui::ink); g.setFont(ui::mono(12.f));
        g.drawText(db <= -59.9f ? String::fromUTF8("−∞") : String(db, 1), f.getX(), 540, f.getWidth(), 18, Justification::centred);
    }
    g.setColour(ui::line); g.fillRect(layerBox.getX() + 16, 572, 268, 1);

    // module rack (v0.2)
    struct Tile { const char* n; const char* d; int col, row, span; };
    const Tile tiles[] = {
        { "01 INTONA",   "Accorda il corpo del suono su una scala o un accordo, anche da MIDI.", 0, 0, 1 },
        { "02 SPECCHIO", "Ribalta lo spettro: la cassa diventa hi-hat e viceversa.", 1, 0, 1 },
        { "03 CASCATA",  "Delay diverso per ogni frequenza: bassi subito, acuti dopo.", 2, 0, 1 },
        { "04 DADI",     "A ogni sedicesimo una mutazione casuale, con lucchetti per step.", 0, 1, 2 },
        { "05 SUONA",    "La batteria suona un'altra traccia in sidechain.", 2, 1, 1 },
    };
    const int tw = (rack.getWidth() - 20) / 3, th = (rack.getHeight() - 10) / 2;
    for (auto& t : tiles)
    {
        auto tr = Rectangle<int>(rack.getX() + t.col * (tw + 10), rack.getY() + t.row * (th + 10), tw * t.span + 10 * (t.span - 1), th);
        g.setColour(ui::line); g.drawRect(tr.toFloat(), 1.f);
        auto in = tr.reduced(16);
        g.setColour(ui::ink.withAlpha(0.45f)); g.setFont(ui::display(28.f));
        g.drawText(t.n, in.removeFromTop(32), Justification::topLeft);
        g.setColour(ui::muted); g.setFont(ui::mono(11.f));
        g.drawFittedText(t.d, in.removeFromTop(48), Justification::topLeft, 3);
        g.setColour(ui::amber); g.setFont(ui::mono(11.f));
        g.drawText(String::fromUTF8("IN ARRIVO · v0.2"), in.removeFromBottom(16), Justification::bottomLeft);
    }
}

// ================================================================== editor
StrataEditor::StrataEditor(StrataProcessor& p)
    : AudioProcessorEditor(&p), proc(p), timePage(p), matterPage(p)
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(content);
    content.setBounds(0, 0, 1200, 800);

    for (auto* t : { &timeTab, &matterTab })
    {
        t->getProperties().set("tab", true);
        content.addAndMakeVisible(t);
    }
    timeTab.onClick = [this] { showPage(0); };
    matterTab.onClick = [this] { showPage(1); };

    prevBtn.onClick = [this] { stepPreset(-1); };
    nextBtn.onClick = [this] { stepPreset(1); };
    diceBtn.getProperties().set("icon", "dice");
    diceBtn.setTooltip("Combinazione casuale delle fasce non bloccate");
    diceBtn.onClick = [this] { proc.randomizeBands(timePage.locks()); };
    for (auto* b : { &prevBtn, &nextBtn, &diceBtn }) content.addAndMakeVisible(b);

    const auto qn = labels::qualities();
    for (int i = 0; i < 3; ++i)
    {
        quality[i].setButtonText(qn[i]);
        quality[i].onClick = [this, i]
        {
            if (auto* prm = proc.apvts.getParameter(ids::quality)) prm->setValueNotifyingHost(prm->convertTo0to1((float) i));
        };
        content.addAndMakeVisible(quality[i]);
    }
    cycleBtn.onClick = [this]
    {
        auto* prm = proc.apvts.getParameter(ids::cycle);
        const int cur = (int) proc.apvts.getRawParameterValue(ids::cycle)->load();
        prm->setValueNotifyingHost(prm->convertTo0to1((float) ((cur + 1) % 4)));
    };
    cycleBtn.setTooltip(String::fromUTF8("Lunghezza del ciclo per la modalità Velocità"));
    content.addAndMakeVisible(cycleBtn);

    for (auto* k : { &mixKnob, &outKnob })
    {
        k->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        content.addAndMakeVisible(k);
    }
    mixAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::mix, mixKnob);
    outAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::out, outKnob);
    mixKnob.setDoubleClickReturnValue(true, 100.0);
    outKnob.setDoubleClickReturnValue(true, 0.0);

    content.addAndMakeVisible(timePage);
    content.addChildComponent(matterPage);

    // layout in design coordinates
    timeTab.setBounds(176, 10, 84, 44);
    matterTab.setBounds(264, 10, 110, 44);
    prevBtn.setBounds(420, 10, 44, 44);
    nextBtn.setBounds(736, 10, 44, 44);
    diceBtn.setBounds(788, 10, 44, 44);
    quality[0].setBounds(900, 10, 74, 44);
    quality[1].setBounds(974, 10, 50, 44);
    quality[2].setBounds(1024, 10, 44, 44);
    timePage.setBounds(0, 64, 1200, 680);
    matterPage.setBounds(0, 64, 1200, 680);
    cycleBtn.setBounds(24, 754, 130, 36);
    mixKnob.setBounds(1010, 750, 44, 44);
    outKnob.setBounds(1132, 750, 44, 44);

    showPage(0);
    setResizable(true, true);
    setResizeLimits(600, 400, 1800, 1200);
    getConstrainer()->setFixedAspectRatio(1.5);
    setSize(1080, 720);
    startTimerHz(30);
}

StrataEditor::~StrataEditor() { stopTimer(); setLookAndFeel(nullptr); }

void StrataEditor::resized()
{
    const float s = (float) getWidth() / 1200.f;
    content.setTransform(AffineTransform::scale(s));
}

void StrataEditor::showPage(int pg)
{
    page = pg;
    timePage.setVisible(pg == 0);
    matterPage.setVisible(pg == 1);
    timeTab.setToggleState(pg == 0, dontSendNotification);
    matterTab.setToggleState(pg == 1, dontSendNotification);
    content.repaint();
}

void StrataEditor::stepPreset(int d)
{
    const int n = proc.getNumPrograms();
    proc.setCurrentProgram((proc.getCurrentProgram() + d + n) % n);
    content.repaint();
}

void StrataEditor::timerCallback()
{
    const int q = (int) proc.apvts.getRawParameterValue(ids::quality)->load();
    for (int i = 0; i < 3; ++i) quality[i].setToggleState(i == q, dontSendNotification);
    cycleBtn.setButtonText("CICLO " + labels::cycles()[(int) proc.apvts.getRawParameterValue(ids::cycle)->load()]);
    if (page == 0) timePage.tick();
    content.repaint(0, 0, 1200, 64);
    content.repaint(0, 744, 1200, 56);
}

void StrataEditor::Content::paint(Graphics& g)
{
    auto& p = ed.proc;
    g.fillAll(ui::ground);
    g.setColour(ui::line);
    g.fillRect(0, 63, 1200, 1);
    g.fillRect(0, 744, 1200, 1);

    // logo with chromatic offset
    auto logo = Rectangle<int>(24, 10, 150, 44);
    g.setFont(ui::display(40.f));
    g.setColour(ui::red);  g.drawText("STRATA", logo.translated(-2, 0), Justification::centredLeft);
    g.setColour(ui::blue); g.drawText("STRATA", logo.translated(2, 0), Justification::centredLeft);
    g.setColour(ui::ink);  g.drawText("STRATA", logo, Justification::centredLeft);

    // preset box
    auto pr = Rectangle<int>(468, 10, 264, 44);
    g.setColour(ui::line2); g.drawRect(pr, 1);
    g.setColour(ui::ink); g.setFont(ui::mono(13.f));
    g.drawText(p.getProgramName(p.getCurrentProgram()), pr, Justification::centred);

    // info
    const double ms = p.latencySamples.load() / p.hostSampleRate.load() * 1000.0;
    g.setColour(ui::muted); g.setFont(ui::mono(11.f));
    g.drawText(String(ms, 1) + " ms", 1076, 14, 100, 16, Justification::right);
    g.drawText(String(p.hostBpm.load(), 0) + String::fromUTF8(" BPM · HOST"), 1056, 32, 120, 16, Justification::right);

    // footer
    const bool dry = p.apvts.getRawParameterValue(ids::transDry)->load() > 0.5f;
    auto db = [&](const char* id) { const float v = p.apvts.getRawParameterValue(id)->load(); return v <= -59.9f ? String::fromUTF8("−∞") : String(v, 1); };
    g.setFont(ui::mono(11.f));
    g.setColour(ui::muted);
    g.drawText("STRATI   T " + db(ids::gT) + "   N " + db(ids::gN) + "   X " + db(ids::gX) + (dry ? "  (DRY)" : ""),
               176, 754, 460, 36, Justification::centredLeft);
    g.drawText("DRY/WET", 930, 754, 76, 36, Justification::centredRight);
    g.drawText("OUT", 1080, 754, 48, 36, Justification::centredRight);
    g.setColour(ui::ink);
    g.drawText(String((int) p.apvts.getRawParameterValue(ids::mix)->load()) + "%", 1056, 754, 50, 36, Justification::centredLeft);
}
