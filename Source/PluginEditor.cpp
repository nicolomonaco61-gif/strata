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

// ================================================================== procedural textures (moodboard)
inline float hash2(int x, int y)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / (float) 0xffffff;
}
inline float vnoise(float x, float y)
{
    const int xi = (int) std::floor(x), yi = (int) std::floor(y);
    const float xf = x - xi, yf = y - yi;
    const float u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    const float a = hash2(xi, yi), b = hash2(xi + 1, yi), c = hash2(xi, yi + 1), d = hash2(xi + 1, yi + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
inline float fbm(float x, float y)
{
    float s = 0, a = 0.5f;
    for (int i = 0; i < 4; ++i) { s += a * vnoise(x, y); x = x * 2.03f + 17.1f; y = y * 2.03f + 3.7f; a *= 0.5f; }
    return s;
}
// domain-warped "liquid" field, 0..1
inline float liquid(float x, float y)
{
    const float qx = fbm(x, y), qy = fbm(x + 5.2f, y + 1.3f);
    const float rx = fbm(x + 3.5f * qx + 1.7f, y + 3.5f * qy + 9.2f);
    const float ry = fbm(x + 3.5f * qx + 8.3f, y + 3.5f * qy + 2.8f);
    return fbm(x + 3.0f * rx, y + 3.0f * ry);
}
inline float smooth01(float e0, float e1, float x) { const float t = jlimit(0.f, 1.f, (x - e0) / (e1 - e0)); return t * t * (3 - 2 * t); }

inline void putPremul(Image::BitmapData& bd, int x, int y, float r, float g, float b, float a)
{
    a = jlimit(0.f, 1.f, a);
    auto* px = (PixelARGB*) bd.getPixelPointer(x, y);
    px->setARGB((uint8) (a * 255.f), (uint8) (jlimit(0.f, 1.f, r) * a * 255.f), (uint8) (jlimit(0.f, 1.f, g) * a * 255.f), (uint8) (jlimit(0.f, 1.f, b) * a * 255.f));
}

// full-window background: grain, blurred glow blobs, liquid halftone, contour blob
const Image& backgroundImage()
{
    static Image img = []
    {
        const int W = 1200, H = 800;
        Image im(Image::ARGB, W, H, true);
        // low-res liquid field for contours
        const int lw = 300, lh = 200;
        std::vector<float> field((size_t) (lw * lh));
        for (int y = 0; y < lh; ++y)
            for (int x = 0; x < lw; ++x)
                field[(size_t) (y * lw + x)] = liquid(x / 70.f, y / 70.f);
        auto fieldAt = [&](float px, float py)
        {
            const float fx = jlimit(0.f, (float) lw - 1.001f, px / 4.f), fy = jlimit(0.f, (float) lh - 1.001f, py / 4.f);
            const int x0 = (int) fx, y0 = (int) fy; const float tx = fx - x0, ty = fy - y0;
            const float a = field[(size_t) (y0 * lw + x0)], b = field[(size_t) (y0 * lw + x0 + 1)];
            const float c = field[(size_t) ((y0 + 1) * lw + x0)], d = field[(size_t) ((y0 + 1) * lw + x0 + 1)];
            return (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty;
        };
        Random rnd(11);
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                float r = 0.039f, g = 0.039f, b = 0.039f;
                // violet grainy glow (top right) and maroon glow (bottom left)
                const float dv = std::hypot((x - 1020.f) / 520.f, (y - 120.f) / 340.f);
                const float gv = std::exp(-dv * dv * 2.2f) * (0.85f + 0.3f * rnd.nextFloat());
                r += gv * 0.20f; g += gv * 0.16f; b += gv * 0.62f;
                const float dm = std::hypot((x - 120.f) / 520.f, (y - 760.f) / 300.f);
                const float gm = std::exp(-dm * dm * 2.4f) * (0.85f + 0.3f * rnd.nextFloat());
                r += gm * 0.36f; g += gm * 0.05f; b += gm * 0.05f;
                // contour lines of the liquid field (topographic blob)
                const float f = fieldAt((float) x, (float) y);
                const float band = std::abs(std::fmod(f * 26.f, 1.f) - 0.5f);
                const float mask = smooth01(0.42f, 0.62f, f);
                const float line = (1.f - smooth01(0.0f, 0.07f, 0.5f - band)) * 0.f + smooth01(0.44f, 0.5f, band);
                r += line * mask * 0.26f; g += line * mask * 0.25f; b += line * mask * 0.23f;
                // film grain
                const float n = (rnd.nextFloat() - 0.5f) * 0.05f;
                putPremul(bd, x, y, r + n, g + n, b + n, 1.f);
            }
        return im;
    }();
    return img;
}

// shared fine grain overlay (transparent)
const Image& grainTile()
{
    static Image img = []
    {
        Image im(Image::ARGB, 256, 256, true);
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random r(3);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x)
            {
                const float v = r.nextFloat();
                putPremul(bd, x, y, v > 0.5f ? 0.93f : 0.f, v > 0.5f ? 0.9f : 0.f, v > 0.5f ? 0.84f : 0.f, std::abs(v - 0.5f) * 0.14f);
            }
        return im;
    }();
    return img;
}

void drawGrain(Graphics& g, Rectangle<int> r, float opacity = 1.f)
{
    Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(r);
    g.setOpacity(opacity);
    for (int y = r.getY(); y < r.getBottom(); y += 256)
        for (int x = r.getX(); x < r.getRight(); x += 256)
            g.drawImageAt(grainTile(), x, y);
}

// "photocopied" text: blur + noisy threshold + chromatic offset
Image distressedText(const String& text, const Font& font, int w, int h, float shift)
{
    const int S = 2;
    Image mask(Image::SingleChannel, w * S, h * S, true);
    {
        Graphics g(mask);
        g.setColour(Colours::white);
        g.setFont(font.withHeight(font.getHeight() * S));
        g.drawText(text, 0, 0, w * S, h * S, Justification::centredLeft, false);
    }
    // box blur (2 passes)
    std::vector<float> a((size_t) (w * S * h * S)), t(a.size());
    { Image::BitmapData bd(mask, Image::BitmapData::readOnly);
      for (int y = 0; y < h * S; ++y) for (int x = 0; x < w * S; ++x) a[(size_t) (y * w * S + x)] = *bd.getPixelPointer(x, y) / 255.f; }
    const int W = w * S, H = h * S, rad = 2;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        { float s = 0; int c = 0; for (int k = -rad; k <= rad; ++k) { const int xx = x + k; if (xx >= 0 && xx < W) { s += a[(size_t) (y * W + xx)]; ++c; } } t[(size_t) (y * W + x)] = s / c; }
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        { float s = 0; int c = 0; for (int k = -rad; k <= rad; ++k) { const int yy = y + k; if (yy >= 0 && yy < H) { s += t[(size_t) (yy * W + x)]; ++c; } } a[(size_t) (y * W + x)] = s / c; }
    }
    auto sample = [&](int x, int y) { return (x < 0 || x >= W || y < 0 || y >= H) ? 0.f : a[(size_t) (y * W + x)]; };
    Image out(Image::ARGB, W, H, true);
    Image::BitmapData bd(out, Image::BitmapData::writeOnly);
    const int sh = (int) (shift * S);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float n = (hash2(x / 2, y / 2) - 0.5f) * 0.32f + (vnoise(x / 9.f, y / 9.f) - 0.5f) * 0.25f;
            auto th = [&](float v) { return smooth01(0.40f + n, 0.56f + n, v); };
            const float rC = th(sample(x + sh, y)), gC = th(sample(x, y)), bC = th(sample(x - sh, y));
            const float al = std::max({ rC, gC, bC });
            if (al <= 0.001f) continue;
            putPremul(bd, x, y, std::max(gC * 0.93f, rC), gC * 0.90f, std::max(gC * 0.84f, bC), al);
        }
    return out;
}

const Image& logoImage()
{
    static Image img = distressedText("STRATA", ui::display(44.f), 170, 52, 2.2f);
    return img;
}

// translucent panel with grain + optional prism edge
void drawPanel(Graphics& g, Rectangle<float> r, bool active, bool prism)
{
    g.setColour(Colour(0xff060606).withAlpha(active ? 0.86f : 0.72f));
    g.fillRect(r);
    drawGrain(g, r.toNearestInt(), 0.8f);
    g.setColour(ui::ink.withAlpha(active ? 0.30f : 0.10f));
    g.drawRect(r, 1.f);
    if (prism)
    {
        ColourGradient gr(ui::red, r.getX(), 0, ui::blue, r.getRight(), 0, false);
        gr.addColour(0.35, ui::amber); gr.addColour(0.65, ui::teal);
        g.setGradientFill(gr);
        g.fillRect(r.getX(), r.getY(), r.getWidth(), 2.f);
        g.setOpacity(0.25f);
        g.fillRect(r.getX(), r.getY() + 2.f, r.getWidth(), 6.f);
        g.setOpacity(1.f);
    }
}

// halftone dot whose size follows a tone 0..1
void halftoneRect(Graphics& g, Rectangle<float> r, float spacing, std::function<float(float /*fx*/, float /*fy*/)> tone, Colour c)
{
    g.setColour(c);
    for (float y = r.getY() + spacing * 0.5f; y < r.getBottom(); y += spacing)
        for (float x = r.getX() + spacing * 0.5f; x < r.getRight(); x += spacing)
        {
            const float tn = jlimit(0.f, 1.f, tone((x - r.getX()) / r.getWidth(), (y - r.getY()) / r.getHeight()));
            const float rad = spacing * 0.5f * std::sqrt(tn) * 1.08f;
            if (rad > 0.25f) g.fillEllipse(x - rad, y - rad, rad * 2, rad * 2);
        }
}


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
    if (on || solid)
    {
        g.setColour(ui::ink); g.fillRect(r);
        // toner speckle on the cream
        Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(r.toNearestInt());
        g.setColour(ui::ground.withAlpha(0.18f));
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 40.f); ++i)
        {
            const float x = r.getX() + hash2(i, (int) r.getX()) * r.getWidth(), y = r.getY() + hash2((int) r.getY(), i) * r.getHeight();
            g.fillRect(x, y, 1.f, 1.f);
        }
    }
    else
    {
        g.setColour(Colour(0xff050505).withAlpha(over ? 0.85f : 0.55f)); g.fillRect(r);
        g.setColour(ui::ink.withAlpha(down ? 0.8f : (over ? 0.38f : 0.16f))); g.drawRect(r, 1.f);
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
    auto r = Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.f);
    const float rad = jmin(r.getWidth(), r.getHeight()) * 0.5f - 2.f;
    const auto c = r.getCentre();
    const int n = 22;
    const float a0 = MathConstants<float>::pi * 0.75f, span = MathConstants<float>::pi * 1.5f;
    // dark core with a soft halftone shading (moodboard sphere)
    g.setColour(Colour(0xff050505)); g.fillEllipse(c.x - rad + 4, c.y - rad + 4, (rad - 4) * 2, (rad - 4) * 2);
    halftoneRect(g, Rectangle<float>(c.x - rad + 5, c.y - rad + 5, (rad - 5) * 2, (rad - 5) * 2), 3.2f,
                 [](float fx, float fy) { const float d = std::hypot(fx - 0.32f, fy - 0.3f); return jmax(0.f, 0.55f - d) * 0.9f; },
                 ui::ink.withAlpha(0.55f));
    const int lit = (int) std::round(pos * (n - 1));
    for (int i = 0; i < n; ++i)
    {
        const float ang = a0 + span * i / (n - 1);
        const float px = c.x + std::cos(ang) * rad, py = c.y + std::sin(ang) * rad;
        const bool on = i <= lit;
        const float d = on ? (i == lit ? 4.6f : 2.8f) : 1.6f;
        Colour col = on ? ui::ink : ui::line2;
        if (i == lit)
        {
            const float t = pos;
            col = t < 0.35f ? ui::red.interpolatedWith(ui::amber, t / 0.35f)
                : t < 0.65f ? ui::amber.interpolatedWith(ui::teal, (t - 0.35f) / 0.3f)
                            : ui::teal.interpolatedWith(ui::blue, (t - 0.65f) / 0.35f);
        }
        g.setColour(col);
        g.fillEllipse(px - d * 0.5f, py - d * 0.5f, d, d);
    }
}

void StrataLNF::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                 Slider::SliderStyle, Slider&)
{
    auto box = Rectangle<float>((float) x, (float) y, (float) w, (float) h);
    auto inner = box.withSizeKeepingCentre(44.f, box.getHeight());
    g.setColour(Colour(0xff040404).withAlpha(0.8f)); g.fillRect(inner);
    g.setColour(ui::ink.withAlpha(0.14f)); g.drawRect(inner, 1.f);
    auto fill = inner.reduced(3.f).withTop(pos);
    if (fill.getHeight() > 2)
    {
        const float H = fill.getHeight();
        halftoneRect(g, fill, 5.f, [H](float fx, float fy) {
            const float top = 1.f - fy;                                   // bigger dots near the cap
            const float wob = 0.12f * std::sin(fx * 9.f + fy * H * 0.06f);
            return 0.18f + 0.82f * std::pow(top, 1.8f) + wob; }, ui::ink);
    }
    ColourGradient gr(ui::red, inner.getX() - 6, 0, ui::blue, inner.getRight() + 6, 0, false);
    gr.addColour(0.35, ui::amber); gr.addColour(0.65, ui::teal);
    g.setGradientFill(gr);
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
    phase += 0.06f;
    repaint();
}

void SpectrumView::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(Colour(0xff040404).withAlpha(0.62f)); g.fillRect(b);
    g.setColour(ui::ink.withAlpha(0.10f)); g.drawRect(b, 1.f);
    plot = b.reduced(1.f).withTrimmedBottom(28.f);

    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
    float edges[6] = { plot.getX(), freqToX(xs[0]), freqToX(xs[1]), freqToX(xs[2]), freqToX(xs[3]), plot.getRight() };

    // selected band: violet haze
    {
        auto sel = Rectangle<float>(edges[selected], plot.getY(), edges[selected + 1] - edges[selected], plot.getHeight());
        ColourGradient haze(Colour(0xff5B4BFF).withAlpha(0.22f), sel.getCentreX(), sel.getY(), Colour(0xff5B4BFF).withAlpha(0.0f), sel.getCentreX(), sel.getBottom(), false);
        g.setGradientFill(haze); g.fillRect(sel);
    }

    // ---- per-pixel liquid halftone with chromatic aberration
    const int W = (int) plot.getWidth(), H = (int) plot.getHeight();
    if (specImg.getWidth() != W || specImg.getHeight() != H) specImg = Image(Image::ARGB, W, H, true);
    const int n = StrataProcessor::kSpecBins;
    std::vector<float> top((size_t) W + 8);
    float minTop = (float) H;
    for (int x = 0; x < W + 8; ++x)
    {
        const float fi = jlimit(0.f, (float) n - 1.001f, ((float) (x - 4) / (float) W) * n - 0.5f);
        const int i0 = (int) fi; const float t = fi - i0;
        const float db = smooth[(size_t) i0] * (1 - t) + smooth[(size_t) i0 + 1] * t;
        const float lvl = jlimit(0.f, 1.f, (db + 96.f) / 96.f);
        top[(size_t) x] = (float) H - (float) H * 0.92f * lvl;
        minTop = std::min(minTop, top[(size_t) x]);
    }
    const float sp = 6.f, ph = phase;
    auto toneAt = [&](float cx, float cy)
    {
        const int xi = jlimit(0, W + 7, (int) cx + 4);
        const float tp = top[(size_t) xi];
        if (cy < tp) return 0.f;
        const float depth = (cy - tp) / (float) H;
        float t = std::pow(jmax(0.f, 1.f - depth * 2.1f), 1.9f) * 0.92f;
        t *= 0.70f + 0.30f * std::sin(ph + cy * 0.045f + cx * 0.011f + std::sin(cx * 0.004f + ph * 0.5f) * 2.f);
        return t;
    };
    auto coverage = [&](float px, float py)
    {
        const float cx = std::floor(px / sp) * sp + sp * 0.5f, cy = std::floor(py / sp) * sp + sp * 0.5f;
        const float rad = sp * 0.5f * std::sqrt(toneAt(cx, cy)) * 0.98f;
        if (rad < 0.3f) return 0.f;
        const float d = std::hypot(px - cx, py - cy);
        return jlimit(0.f, 1.f, rad - d + 0.5f);
    };
    {
        Image::BitmapData bd(specImg, Image::BitmapData::writeOnly);
        const int y0 = jmax(0, (int) minTop - 8);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                auto* px = (PixelARGB*) bd.getPixelPointer(x, y);
                if (y < y0) { px->setARGB(0, 0, 0, 0); continue; }
                const float rC = coverage((float) x + 1.f, (float) y), gC = coverage((float) x, (float) y), bC = coverage((float) x - 1.f, (float) y);
                const float R = jmax(gC * 0.93f, rC * 0.95f), G = gC * 0.90f + jmin(rC, bC) * 0.05f, B = jmax(gC * 0.84f, bC * 0.9f);
                const float A = jmax(rC, jmax(gC, bC));
                px->setARGB((uint8) (A * 255), (uint8) (jmin(R, A) * 255), (uint8) (jmin(G, A) * 255), (uint8) (jmin(B, A) * 255));
            }
    }
    g.setOpacity(1.f);
    g.drawImageAt(specImg, (int) plot.getX(), (int) plot.getY());

    // prism contour with glow
    Path curve;
    for (int x = 0; x < W; x += 3)
    {
        const float yy = plot.getY() + top[(size_t) x + 4] - 10.f;
        if (x == 0) curve.startNewSubPath(plot.getX() + x, yy); else curve.lineTo(plot.getX() + x, yy);
    }
    ColourGradient grad(ui::red, plot.getX(), 0, ui::blue, plot.getRight(), 0, false);
    grad.addColour(0.35, ui::amber); grad.addColour(0.65, ui::teal);
    g.setGradientFill(grad);
    g.setOpacity(0.18f); g.strokePath(curve, PathStrokeType(9.f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setOpacity(0.35f); g.strokePath(curve, PathStrokeType(4.f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setOpacity(1.0f);  g.strokePath(curve, PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    drawGrain(g, plot.toNearestInt(), 1.f);

    // dividers
    for (int i = 1; i <= 4; ++i)
    {
        const float x = edges[i];
        g.setColour(ui::ink.withAlpha(0.45f));
        const float dash[] = { 2.f, 4.f };
        g.drawDashedLine(Line<float>(x, plot.getY(), x, plot.getBottom()), dash, 2, 1.f);
        auto hnd = Rectangle<float>(x - 6.f, plot.getCentreY() - 18.f, 12.f, 36.f);
        g.setColour(dragging == i - 1 ? ui::amber : ui::ink);
        g.fillRect(hnd);
        g.setColour(ui::ground.withAlpha(0.6f));
        for (int k = 0; k < 3; ++k) g.fillRect(hnd.getX() + 3.f, hnd.getCentreY() - 5.f + k * 5.f, 6.f, 1.f);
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
    drawPanel(g, b, selected, selected);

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
        auto col = Rectangle<float>((float) mapArea.getX() + i * (bw + gap), (float) mapArea.getBottom() - h, bw, h);
        halftoneRect(g, col, 4.f, [](float, float fy) { return 0.25f + 0.75f * std::pow(1.f - fy, 1.4f); }, ui::ink);
    }
    g.setColour(ui::ink.withAlpha(0.2f));
    g.fillRect((float) mapArea.getX(), (float) mapArea.getBottom() + 2.f, (float) mapArea.getWidth(), 1.f);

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

// ================================================================== MATTER widgets
Knob::Knob(AudioProcessorValueTreeState& st, const String& id, const String& cap, std::function<String(float)> f)
    : caption(cap), fmt(std::move(f))
{
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(st, id, slider);
}
void Knob::resized() { slider.setBounds(getLocalBounds().removeFromTop(46).withSizeKeepingCentre(46, 46)); }
void Knob::paint(Graphics& g)
{
    auto r = getLocalBounds(); r.removeFromTop(48);
    g.setColour(ui::ink); g.setFont(ui::mono(11.f));
    g.drawText(fmt((float) slider.getValue()), r.removeFromTop(16), Justification::centred);
    g.setColour(ui::muted); g.setFont(ui::mono(9.f));
    g.drawText(caption, r.removeFromTop(14), Justification::centred);
}

void KeysView::paint(Graphics& g)
{
    const int root = (int) proc.apvts.getRawParameterValue("intona_root")->load();
    const auto& ch = strata::chordTable()[(size_t) jlimit(0, 7, (int) proc.apvts.getRawParameterValue("intona_chord")->load())];
    const bool black[12] = { 0,1,0,1,0,0,1,0,1,0,1,0 };
    const float w = (float) getWidth() / 12.f;
    for (int i = 0; i < 12; ++i)
    {
        auto r = Rectangle<float>(i * w, 0, w - 2.f, (float) getHeight());
        const int pc = ((i - root) % 12 + 12) % 12;
        g.setColour(ch[(size_t) pc] ? ui::ink : (black[i] ? Colour(0xff1A1916) : ui::ground));
        g.fillRect(r);
        g.setColour(i == root ? ui::amber : ui::line2);
        g.drawRect(r, i == root ? 2.f : 1.f);
        g.setColour(ch[(size_t) pc] ? ui::ground : ui::muted);
        g.setFont(ui::mono(9.f));
        g.drawText(labels::notes()[i], r.removeFromBottom(16.f).toNearestInt(), Justification::centred);
    }
}
void KeysView::mouseUp(const MouseEvent& e)
{
    const int i = jlimit(0, 11, (int) (e.position.x / ((float) getWidth() / 12.f)));
    if (auto* prm = proc.apvts.getParameter("intona_root")) prm->setValueNotifyingHost(prm->convertTo0to1((float) i));
    repaint();
}

void StepGrid::paint(Graphics& g)
{
    const float gap = 4.f, w = ((float) getWidth() - gap * 15.f) / 16.f;
    const int playing = proc.dadiStep.load();
    const bool on = proc.apvts.getRawParameterValue("dadi_on")->load() > 0.5f;
    const auto glyph = labels::dadiGlyph();
    for (int i = 0; i < 16; ++i)
    {
        auto r = Rectangle<float>(i * (w + gap), 0, w, (float) getHeight() - 8.f);
        const int op = (int) proc.apvts.getRawParameterValue("dadi_s" + String(i + 1))->load();
        const bool locked = proc.dadiLocks[(size_t) i].load();
        g.setColour(op == 0 ? ui::ground : ui::ink); g.fillRect(r);
        g.setColour(locked ? ui::amber : ui::line2); g.drawRect(r, locked ? 2.f : 1.f);
        g.setColour(op == 0 ? ui::muted : ui::ground);
        g.setFont(ui::monoSemi(15.f));
        g.drawText(glyph[op], r.toNearestInt(), Justification::centred);
        if (locked) { g.setFont(ui::mono(8.f)); g.drawText("LOCK", r.removeFromBottom(16.f).toNearestInt(), Justification::centred); }
        if (on && i == playing) { g.setColour(ui::amber); g.fillRect(r.getX(), (float) getHeight() - 4.f, w, 4.f); }
        if ((i % 4) == 0) { g.setColour(ui::muted); g.setFont(ui::mono(8.f)); }
    }
}
void StepGrid::mouseUp(const MouseEvent& e)
{
    const float w = (float) getWidth() / 16.f;
    const int i = jlimit(0, 15, (int) (e.position.x / w));
    if (e.mods.isPopupMenu() || e.mods.isAltDown() || e.mods.isCommandDown())
        proc.dadiLocks[(size_t) i] = ! proc.dadiLocks[(size_t) i].load();
    else if (auto* prm = proc.apvts.getParameter("dadi_s" + String(i + 1)))
    {
        const int cur = (int) proc.apvts.getRawParameterValue("dadi_s" + String(i + 1))->load();
        prm->setValueNotifyingHost(prm->convertTo0to1((float) ((cur + 1) % strata::NumDadiOps)));
    }
    repaint();
}

// ================================================================== MATTER page
TextButton& MatterPage::power(const String& id)
{
    auto* b = powers.add(new TextButton("ON"));
    b->setClickingTogglesState(true);
    b->getProperties().set("fs", 10.0);
    addAndMakeVisible(b);
    powerAtts.add(new BA(proc.apvts, id, *b));
    powerIds.add(id);
    b->onClick = [this] { repaint(); };
    return *b;
}

void MatterPage::setChoice(const String& id, int v)
{
    if (auto* prm = proc.apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1((float) v));
    repaint();
}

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
    dryAtt = std::make_unique<BA>(proc.apvts, ids::transDry, dryBtn);

    for (auto id : { "intona_on", "mirror_on", "casc_on", "dadi_on", "suona_on" }) power(id);

    auto pctFmt = [](float v) { return String((int) std::round(v)) + "%"; };
    auto& st = proc.apvts;
    kStrength = std::make_unique<Knob>(st, "intona_str", "FORZA", pctFmt);
    kPivot    = std::make_unique<Knob>(st, "mirror_pivot", "PIVOT", [](float v) { return String((int) v) + " Hz"; });
    kMirMix   = std::make_unique<Knob>(st, "mirror_mix", "MIX", pctFmt);
    kCascMs   = std::make_unique<Knob>(st, "casc_ms", "TEMPO", [](float v) { return String((int) v) + " ms"; });
    kCascFb   = std::make_unique<Knob>(st, "casc_fb", "FEEDBACK", pctFmt);
    kCascMix  = std::make_unique<Knob>(st, "casc_mix", "MIX", pctFmt);
    kChaos    = std::make_unique<Knob>(st, "dadi_chaos", "CAOS", pctFmt);
    kSuMix    = std::make_unique<Knob>(st, "suona_mix", "MIX", pctFmt);
    kSuHits   = std::make_unique<Knob>(st, "suona_hits", "COLPI", pctFmt);
    kSuBands  = std::make_unique<Knob>(st, "suona_bands", "BANDE", [](float v) { return labels::bandsN()[jlimit(0, 3, (int) std::round(v))]; });
    for (auto* k : { kStrength.get(), kPivot.get(), kMirMix.get(), kCascMs.get(), kCascFb.get(), kCascMix.get(),
                     kChaos.get(), kSuMix.get(), kSuHits.get(), kSuBands.get() })
        addAndMakeVisible(k);

    addAndMakeVisible(keys);
    const auto cn = labels::chords();
    for (int i = 0; i < cn.size(); ++i)
    {
        auto* c = chordChips.add(new TextButton(cn[i]));
        c->getProperties().set("fs", 9.5);
        c->onClick = [this, i] { setChoice("intona_chord", i); };
        addAndMakeVisible(c);
    }
    for (int i = 0; i < 2; ++i)
    {
        auto* c = dirChips.add(new TextButton(i == 0 ? "ACUTI DOPO" : "BASSI DOPO"));
        c->getProperties().set("fs", 9.5);
        c->onClick = [this, i] { setChoice("casc_dir", i); };
        addAndMakeVisible(c);
        auto* r = rateChips.add(new TextButton(i == 0 ? "1/16" : "1/8"));
        r->getProperties().set("fs", 9.5);
        r->onClick = [this, i] { setChoice("dadi_rate", i); };
        addAndMakeVisible(r);
    }
    addAndMakeVisible(steps);
    diceBtn.getProperties().set("icon", "dice");
    diceBtn.setTooltip("Rilancia gli step non bloccati");
    diceBtn.onClick = [this] { proc.randomizeDadi(); steps.repaint(); };
    addAndMakeVisible(diceBtn);
}

void MatterPage::resized()
{
    layerBox = { 24, 16, 300, 648 };
    const int colW = (300 - 32 - 20) / 3;
    for (int i = 0; i < 3; ++i)
        faders[i].setBounds(layerBox.getX() + 16 + i * (colW + 10), 150, colW, 380);
    dryBtn.setBounds(layerBox.getX() + 16, 588, 268, 32);

    const int x0 = 340, y0 = 16, tw = 272, th = 319;
    tIntona = { x0, y0, tw, th };
    tMirror = { x0 + tw + 10, y0, tw, th };
    tCasc   = { x0 + 2 * (tw + 10), y0, tw, th };
    tDadi   = { x0, y0 + th + 10, 2 * tw + 10, th };
    tSuona  = { x0 + 2 * (tw + 10), y0 + th + 10, tw, th };
    const Rectangle<int> tiles[5] = { tIntona, tMirror, tCasc, tDadi, tSuona };
    for (int i = 0; i < 5; ++i) powers[i]->setBounds(tiles[i].getRight() - 14 - 48, tiles[i].getY() + 14, 48, 28);

    auto knobRow = [](Rectangle<int> t, std::initializer_list<Knob*> ks, bool right = true)
    {
        auto row = t.reduced(14).removeFromBottom(80);
        const int n = (int) ks.size();
        int x = right ? row.getRight() - n * 72 : row.getX();
        for (auto* k : ks) { k->setBounds(x, row.getY(), 72, 80); x += 72; }
    };
    // INTONA
    keys.setBounds(tIntona.getX() + 14, tIntona.getY() + 56, tIntona.getWidth() - 28, 60);
    for (int i = 0; i < chordChips.size(); ++i)
        chordChips[i]->setBounds(tIntona.getX() + 14 + (i % 4) * 62, tIntona.getY() + 126 + (i / 4) * 30, 58, 26);
    knobRow(tIntona, { kStrength.get() });
    // SPECCHIO
    knobRow(tMirror, { kPivot.get(), kMirMix.get() });
    // CASCATA
    for (int i = 0; i < 2; ++i) dirChips[i]->setBounds(tCasc.getX() + 14 + i * 96, tCasc.getY() + 160, 92, 26);
    knobRow(tCasc, { kCascMs.get(), kCascFb.get(), kCascMix.get() });
    // DADI
    for (int i = 0; i < 2; ++i) rateChips[i]->setBounds(tDadi.getRight() - 14 - 48 - 8 - 44 - 8 - (2 - i) * 52, tDadi.getY() + 14, 48, 28);
    diceBtn.setBounds(tDadi.getRight() - 14 - 48 - 8 - 44, tDadi.getY() + 14, 44, 28);
    steps.setBounds(tDadi.getX() + 14, tDadi.getY() + 56, tDadi.getWidth() - 28, 150);
    knobRow(tDadi, { kChaos.get() });
    // SUONA
    knobRow(tSuona, { kSuMix.get(), kSuHits.get(), kSuBands.get() });
}

void MatterPage::tick()
{
    const int chord = (int) proc.apvts.getRawParameterValue("intona_chord")->load();
    for (int i = 0; i < chordChips.size(); ++i) chordChips[i]->setToggleState(i == chord, dontSendNotification);
    const int dir = (int) proc.apvts.getRawParameterValue("casc_dir")->load();
    const int rate = (int) proc.apvts.getRawParameterValue("dadi_rate")->load();
    for (int i = 0; i < 2; ++i) { dirChips[i]->setToggleState(i == dir, dontSendNotification); rateChips[i]->setToggleState(i == rate, dontSendNotification); }
    steps.repaint(); keys.repaint();
    repaint(tSuona); repaint(tMirror); repaint(tCasc);
}

void MatterPage::paint(Graphics& g)
{
    // ---------------- layers
    drawPanel(g, layerBox.toFloat(), false, false);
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

    // ---------------- tiles
    auto v = [this](const char* id) { return proc.apvts.getRawParameterValue(id)->load(); };
    struct T { Rectangle<int> r; const char* name; const char* layers; const char* onId; };
    const T tiles[5] = { { tIntona, "01 INTONA", "T . N", "intona_on" }, { tMirror, "02 SPECCHIO", "T . N . X", "mirror_on" },
                         { tCasc, "03 CASCATA", "T . N", "casc_on" }, { tDadi, "04 DADI", "TUTTO", "dadi_on" },
                         { tSuona, "05 SUONA", "SIDECHAIN", "suona_on" } };
    for (auto& t : tiles)
    {
        const bool on = v(t.onId) > 0.5f;
        drawPanel(g, t.r.toFloat(), on, on);
        auto head = t.r.reduced(14).removeFromTop(28);
        g.setColour(on ? ui::ink : ui::ink.withAlpha(0.55f)); g.setFont(ui::display(26.f));
        g.drawText(t.name, head, Justification::centredLeft);
        g.setColour(ui::muted); g.setFont(ui::mono(9.f));
        const int nameW = (int) ui::display(26.f).getStringWidthFloat(t.name);
        g.drawText(t.layers, head.withTrimmedLeft(nameW + 10), Justification::centredLeft);
    }

    // INTONA: chord name
    {
        const int root = (int) v("intona_root"), chord = (int) v("intona_chord");
        auto rr = tIntona.reduced(14); rr.removeFromTop(194);
        g.setColour(ui::ink); g.setFont(ui::monoSemi(22.f));
        g.drawText(labels::notes()[root] + labels::chordSuffix()[chord], rr.removeFromTop(30), Justification::topLeft);
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        g.drawFittedText("clic sui tasti: tonica", rr.removeFromTop(16), Justification::topLeft, 1);
    }
    // SPECCHIO: curve
    {
        auto area = Rectangle<float>((float) tMirror.getX() + 14, (float) tMirror.getY() + 56, (float) tMirror.getWidth() - 28, 96);
        const float piv = v("mirror_pivot");
        const float px = area.getX() + area.getWidth() * (std::log10(piv) - std::log10(20.f)) / 3.f;
        Path a, b;
        for (int i = 0; i <= 60; ++i)
        {
            const float x = area.getX() + area.getWidth() * i / 60.f;
            const float y1 = area.getBottom() - area.getHeight() * (0.15f + 0.7f * std::exp(-std::pow((i - 12) / 14.f, 2.f)));
            const float xm = 2 * px - x;
            if (i == 0) { a.startNewSubPath(x, y1); b.startNewSubPath(xm, y1); } else { a.lineTo(x, y1); b.lineTo(xm, y1); }
        }
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(area.toNearestInt());
        const float dash[] = { 3.f, 3.f };
        Path dashed; PathStrokeType(1.5f).createDashedStroke(dashed, a, dash, 2);
        g.setColour(ui::muted); g.fillPath(dashed);
        g.setColour(ui::ink); g.strokePath(b, PathStrokeType(2.f));
        g.setColour(ui::amber); g.fillRect(px - 1.f, area.getY(), 2.f, area.getHeight());
    }
    {
        auto rr = tMirror.reduced(14); rr.removeFromTop(160);
        g.setColour(ui::ink); g.setFont(ui::monoSemi(20.f));
        g.drawText(String((int) v("mirror_pivot")) + " Hz", rr.removeFromTop(26), Justification::topLeft);
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        g.drawFittedText(String::fromUTF8("Ribalta lo spettro attorno al pivot:\ncassa ↔ hi-hat"), rr.removeFromTop(30), Justification::topLeft, 2);
    }
    // CASCATA: delay curve
    {
        auto area = Rectangle<float>((float) tCasc.getX() + 14, (float) tCasc.getY() + 56, (float) tCasc.getWidth() - 28, 92);
        const bool high = v("casc_dir") < 0.5f;
        const float amt = v("casc_ms") / 1000.f;
        Path p; p.startNewSubPath(area.getX(), area.getBottom());
        for (int i = 0; i <= 40; ++i)
        {
            float x = i / 40.f; const float d = std::pow(high ? x : 1.f - x, 0.8f) * amt;
            p.lineTo(area.getX() + area.getWidth() * x, area.getBottom() - area.getHeight() * (0.04f + 0.96f * d));
        }
        p.lineTo(area.getRight(), area.getBottom()); p.closeSubPath();
        g.setFillType(FillType(tileDots(), AffineTransform()));
        g.fillPath(p);
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        auto rr = tCasc.reduced(14); rr.removeFromTop(178);
        g.drawFittedText(high ? "bassi subito, acuti dopo" : "acuti subito, bassi dopo", rr.removeFromTop(16), Justification::topLeft, 1);
    }
    // DADI legend
    {
        auto rr = tDadi.reduced(14); rr.removeFromTop(214);
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        g.drawFittedText(String::fromUTF8("·  ORIGINALE   M  SPECCHIO   ↓  OTTAVA GIÙ   A  ALIENO\nF  FREEZE   R  REVERSE   S  STUTTER   K  SCHELETRO\nclic: cambia step   ·   tasto destro: blocca   ·   dado: rilancia"),
                         rr.withTrimmedRight(90).removeFromTop(48), Justification::topLeft, 3);
    }
    // SUONA status
    {
        auto box = Rectangle<int>(tSuona.getX() + 14, tSuona.getY() + 56, tSuona.getWidth() - 28, 70);
        g.setColour(ui::line2); g.drawRect(box, 1);
        const bool con = proc.sidechainConnected.load();
        const float lvl = proc.sidechainLevel.load();
        const float db = 20.f * std::log10(lvl + 1e-6f);
        g.setFont(ui::mono(10.f));
        g.setColour(con ? ui::ink : ui::muted);
        g.drawText(con ? (db > -70.f ? "SIDECHAIN  ATTIVO" : "SIDECHAIN  SILENZIO") : "SIDECHAIN  NON COLLEGATO", box.reduced(10, 8).removeFromTop(16), Justification::centredLeft);
        auto bar = box.reduced(10, 8).removeFromBottom(14).toFloat();
        g.setColour(ui::deep); g.fillRect(bar);
        const float fill = jlimit(0.f, 1.f, (db + 70.f) / 70.f);
        g.setFillType(FillType(tileDots(), AffineTransform()));
        g.fillRect(bar.withWidth(bar.getWidth() * (con ? fill : 0.f)).toNearestInt());
        g.setColour(ui::muted); g.setFont(ui::mono(10.f));
        auto rr = tSuona.reduced(14); rr.removeFromTop(122);
        g.drawFittedText("La batteria suona la traccia in sidechain.\nIn FL: Sidechain to this track, poi\nassegna l'ingresso sidechain del plugin.",
                         rr.removeFromTop(46), Justification::topLeft, 3);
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
    if (page == 0) timePage.tick(); else matterPage.tick();
    content.repaint(0, 0, 1200, 64);
    content.repaint(0, 744, 1200, 56);
}

void StrataEditor::Content::paint(Graphics& g)
{
    auto& p = ed.proc;
    g.setOpacity(1.f);
    g.drawImageAt(backgroundImage(), 0, 0);
    g.setColour(ui::ink.withAlpha(0.08f));
    g.fillRect(0, 63, 1200, 1);
    g.fillRect(0, 744, 1200, 1);

    // photocopied logo
    g.setOpacity(1.f);
    g.drawImage(logoImage(), Rectangle<float>(18.f, 6.f, 170.f, 52.f));

    // preset box
    auto pr = Rectangle<int>(468, 10, 264, 44);
    g.setColour(Colour(0xff050505).withAlpha(0.55f)); g.fillRect(pr);
    g.setColour(ui::ink.withAlpha(0.16f)); g.drawRect(pr, 1);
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
