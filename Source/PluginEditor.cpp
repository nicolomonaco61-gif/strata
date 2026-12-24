// STRATA editor - "collage" look built from the moodboard:
// liquid chrome halftone, grainy violet / flame glows, rainbow arcs, eclipse rings,
// stipple, photocopied paper cards, ink-bleed and halftone-blur type.
#include "PluginEditor.h"
#include "BinaryData.h"
#include <cstring>

using namespace juce;

// ================================================================== fonts & colours
namespace
{
Typeface::Ptr tf(const char* data, int size) { return Typeface::createSystemTypefaceFor(data, (size_t) size); }

// All cached JUCE objects (fonts, generated images, memo caches) live here and are
// owned by the open editor(s) — created when the first editor opens, freed when the
// last one closes (ensureAssets / releaseAssets). They must NEVER be function-local
// statics: a Windows host unloads the plugin DLL when the last instance is removed,
// and destroying JUCE objects at DLL-unload time (after JUCE's own singletons are
// gone) crashed the project. macOS keeps the bundle loaded, so it never showed there.
struct Assets
{
    Typeface::Ptr disp   { tf(BinaryData::DispBlack_ttf, BinaryData::DispBlack_ttfSize) };
    Typeface::Ptr italic { tf(BinaryData::DispItalic_ttf, BinaryData::DispItalic_ttfSize) };
    Typeface::Ptr bold   { tf(BinaryData::TightBold_ttf, BinaryData::TightBold_ttfSize) };
    Typeface::Ptr text   { tf(BinaryData::TextMed_ttf, BinaryData::TextMed_ttfSize) };
    Image background, paperGrainImg, darkGrainImg, specHandle[2];
    std::map<String, Image> ink, scaled;
};
std::unique_ptr<Assets> gAssets;
int gAssetUsers = 0;
Assets& assets() { jassert(gAssets != nullptr); return *gAssets; }

Typeface::Ptr tfDisp()   { return assets().disp; }
Typeface::Ptr tfItalic() { return assets().italic; }
Typeface::Ptr tfBold()   { return assets().bold; }
Typeface::Ptr tfText()   { return assets().text; }
}

namespace strata_assets
{
void ensure()  { if (gAssetUsers++ == 0) gAssets = std::make_unique<Assets>(); }
void release() { if (gAssetUsers > 0 && --gAssetUsers == 0) gAssets.reset(); }
bool allocated() { return gAssets != nullptr; }
}

Font ui::display(float h) { return Font(FontOptions(tfDisp()).withHeight(h)); }
Font ui::italic(float h)  { return Font(FontOptions(tfItalic()).withHeight(h)); }
Font ui::bold(float h)    { return Font(FontOptions(tfBold()).withHeight(h)); }
Font ui::text(float h)    { return Font(FontOptions(tfText()).withHeight(h)); }

Colour ui::prism(float t)
{
    const Colour stops[6] = { red, orange, yellow, teal, blue, lilac };
    t = jlimit(0.f, 1.f, t) * 5.f;
    const int i = jmin(4, (int) t);
    return stops[i].interpolatedWith(stops[i + 1], t - (float) i);
}
Colour ui::bandColour(int b)
{
    const Colour c[5] = { orange, yellow, teal, blue, lilac };
    return c[jlimit(0, 4, b)];
}

// ================================================================== procedural material
namespace
{
inline float hash2(int x, int y)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / (float) 0xffffff;
}
inline float vnoise(float x, float y)
{
    const int xi = (int) std::floor(x), yi = (int) std::floor(y);
    const float xf = x - (float) xi, yf = y - (float) yi;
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
inline float liquid(float x, float y)
{
    const float qx = fbm(x, y), qy = fbm(x + 5.2f, y + 1.3f);
    const float rx = fbm(x + 3.5f * qx + 1.7f, y + 3.5f * qy + 9.2f);
    const float ry = fbm(x + 3.5f * qx + 8.3f, y + 3.5f * qy + 2.8f);
    return fbm(x + 3.0f * rx, y + 3.0f * ry);
}
inline float sstep(float e0, float e1, float x) { const float t = jlimit(0.f, 1.f, (x - e0) / (e1 - e0)); return t * t * (3 - 2 * t); }

inline void putPremul(Image::BitmapData& bd, int x, int y, float r, float g, float b, float a)
{
    a = jlimit(0.f, 1.f, a);
    auto* px = (PixelARGB*) bd.getPixelPointer(x, y);
    px->setARGB((uint8) (a * 255.f), (uint8) (jlimit(0.f, 1.f, r) * a * 255.f),
                (uint8) (jlimit(0.f, 1.f, g) * a * 255.f), (uint8) (jlimit(0.f, 1.f, b) * a * 255.f));
}

// rainbow arcs like a refraction ring
void rainbowArc(Graphics& g, Point<float> c, float r, float a0, float a1, float spread, float alpha)
{
    for (int layer = 0; layer < 3; ++layer)
    {
        const float w = layer == 0 ? 22.f : (layer == 1 ? 9.f : 3.f);
        const float al = alpha * (layer == 0 ? 0.10f : (layer == 1 ? 0.28f : 0.9f));
        for (int i = 0; i < 6; ++i)
        {
            Path p; p.addCentredArc(c.x, c.y, r + i * spread, r + i * spread, 0, a0, a1, true);
            g.setColour(ui::prism(i / 5.f).withAlpha(al));
            g.strokePath(p, PathStrokeType(w));
        }
    }
}

// full window: grain, violet + flame glows, liquid chrome halftone, rainbow arc
const Image& backgroundImage()
{
    auto& A = assets();
    if (A.background.isValid()) return A.background;
    A.background = []
    {
        const int W = 1200, H = 800;
        Image im(Image::ARGB, W, H, true);
        {
            Image::BitmapData bd(im, Image::BitmapData::writeOnly);
            Random rnd(11);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    float r = 0.035f, g = 0.035f, b = 0.04f;
                    const float n1 = 0.75f + 0.5f * rnd.nextFloat();
                    // violet / lilac grainy glow (top right)
                    const float dv = std::hypot((x - 1050.f) / 560.f, (y - 60.f) / 380.f);
                    const float gv = std::exp(-dv * dv * 2.0f) * n1;
                    const float dl = std::hypot((x - 1150.f) / 260.f, (y + 40.f) / 200.f);
                    const float gl = std::exp(-dl * dl * 2.0f) * n1;
                    r += gv * 0.22f + gl * 0.45f; g += gv * 0.18f + gl * 0.30f; b += gv * 0.75f + gl * 0.50f;
                    // teal -> orange flame (bottom left)
                    const float wob = 40.f * std::sin(y * 0.012f);
                    const float df = std::hypot((x - 90.f - wob) / 300.f, (y - 860.f) / 330.f);
                    const float gf = std::exp(-df * df * 2.2f) * n1;
                    const float dt = std::hypot((x - 40.f) / 380.f, (y - 560.f) / 300.f);
                    const float gt = std::exp(-dt * dt * 2.4f) * n1;
                    r += gf * 0.95f + gt * 0.02f; g += gf * 0.38f + gt * 0.20f; b += gf * 0.08f + gt * 0.20f;
                    // maroon stain (center left)
                    const float dm = std::hypot((x - 420.f) / 420.f, (y - 520.f) / 220.f);
                    const float gm = std::exp(-dm * dm * 2.5f);
                    r += gm * 0.14f; g += gm * 0.02f; b += gm * 0.03f;
                    const float n = (rnd.nextFloat() - 0.5f) * 0.10f;
                    putPremul(bd, x, y, r + n, g + n, b + n, 1.f);
                }
        }
        Graphics gr(im);
        // liquid chrome rendered as halftone (bottom right + left edge)
        const float sp = 6.f;
        for (float y = sp * 0.5f; y < H; y += sp)
            for (float x = sp * 0.5f; x < W; x += sp)
            {
                const float m1 = std::exp(-std::pow(std::hypot((x - 1180.f) / 300.f, (y - 820.f) / 170.f), 2.f) * 2.f) * 0.8f;
                const float m2 = std::exp(-std::pow(std::hypot((x + 40.f) / 180.f, (y - 300.f) / 320.f), 2.f) * 2.f);
                const float mask = jmax(m1, m2);
                if (mask < 0.03f) continue;
                const float f = liquid(x / 240.f, y / 240.f);
                const float bands = 0.5f + 0.5f * std::sin(f * 22.f);
                const float tone = std::pow(bands, 2.2f) * mask;
                const float rad = sp * 0.5f * std::sqrt(tone) * 1.05f;
                if (rad < 0.35f) continue;
                gr.setColour(ui::cream.withAlpha(0.55f));
                gr.fillEllipse(x - rad, y - rad, rad * 2, rad * 2);
            }
        rainbowArc(gr, { 1420.f, 1300.f }, 640.f, -1.15f, -0.2f, 4.f, 0.4f);
        rainbowArc(gr, { -200.f, -120.f }, 330.f, 1.7f, 2.9f, 3.f, 0.35f);
        return im;
    }();
    return A.background;
}

// dark speckles for paper
const Image& paperGrain()
{
    auto& A = assets();
    if (A.paperGrainImg.isValid()) return A.paperGrainImg;
    A.paperGrainImg = []
    {
        Image im(Image::ARGB, 256, 256, true);
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random r(5);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x)
            {
                const float v = r.nextFloat();
                const float blot = vnoise(x / 18.f, y / 18.f);
                const float a = (v > 0.93f ? 0.35f : 0.f) + (v < 0.02f ? 0.6f : 0.f) + std::max(0.f, blot - 0.74f) * 0.35f;
                putPremul(bd, x, y, 0.05f, 0.04f, 0.04f, a);
            }
        return im;
    }();
    return A.paperGrainImg;
}

// light speckles for dark surfaces
const Image& darkGrain()
{
    auto& A = assets();
    if (A.darkGrainImg.isValid()) return A.darkGrainImg;
    A.darkGrainImg = []
    {
        Image im(Image::ARGB, 256, 256, true);
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        Random r(3);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x)
            {
                const float v = r.nextFloat();
                putPremul(bd, x, y, 0.94f, 0.91f, 0.85f, v > 0.5f ? (v - 0.5f) * 0.16f : 0.f);
            }
        return im;
    }();
    return A.darkGrainImg;
}

void tile(Graphics& g, const Image& im, Rectangle<int> r, float opacity)
{
    Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(r);
    g.setOpacity(opacity);
    for (int y = r.getY(); y < r.getBottom(); y += im.getHeight())
        for (int x = r.getX(); x < r.getRight(); x += im.getWidth())
            g.drawImageAt(im, x, y);
}

// ---------------------------------------------------------------- ink type
// style 0: ink bleed (photocopied letters), style 1: halftone blur ("USER" poster)
Image inkText(const String& text, const Font& font, int w, int h, Colour col, int style, Justification just = Justification::centredLeft)
{
    auto& cache = assets().ink;
    const String key = text + "|" + String(font.getHeight()) + "|" + font.getTypefaceName() + "|" + String(w) + "x" + String(h)
                     + "|" + col.toString() + "|" + String(style) + "|" + String(just.getFlags());
    if (auto it = cache.find(key); it != cache.end()) return it->second;

    const int S = 2, W = w * S, H = h * S;
    Image mask(Image::SingleChannel, W, H, true);
    { Graphics g(mask); g.setColour(Colours::white); g.setFont(font.withHeight(font.getHeight() * S)); g.drawText(text, 0, 0, W, H, just, false); }
    std::vector<float> a((size_t) (W * H)), t(a.size());
    { Image::BitmapData bd(mask, Image::BitmapData::readOnly);
      for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) a[(size_t) (y * W + x)] = *bd.getPixelPointer(x, y) / 255.f; }
    const int rad = style == 0 ? 2 : 9;
    for (int pass = 0; pass < (style == 0 ? 1 : 3); ++pass)
    {
        for (int y = 0; y < H; ++y) { float s = 0; int c = 0;
            for (int x = -rad; x < W + rad; ++x)
            {
                if (x + rad < W) { s += a[(size_t) (y * W + x + rad)]; ++c; }
                if (x - rad - 1 >= 0) { s -= a[(size_t) (y * W + x - rad - 1)]; --c; }
                if (x >= 0 && x < W) t[(size_t) (y * W + x)] = s / (float) jmax(1, c);
            } }
        for (int x = 0; x < W; ++x) { float s = 0; int c = 0;
            for (int y = -rad; y < H + rad; ++y)
            {
                if (y + rad < H) { s += t[(size_t) ((y + rad) * W + x)]; ++c; }
                if (y - rad - 1 >= 0) { s -= t[(size_t) ((y - rad - 1) * W + x)]; --c; }
                if (y >= 0 && y < H) a[(size_t) (y * W + x)] = s / (float) jmax(1, c);
            } }
    }
    Image out(Image::ARGB, W, H, true);
    {
        Image::BitmapData bd(out, Image::BitmapData::writeOnly);
        const float cr = col.getFloatRed(), cg = col.getFloatGreen(), cb = col.getFloatBlue(), ca = col.getFloatAlpha();
        const float sp = 7.f;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                float v = a[(size_t) (y * W + x)], al;
                if (style == 0)
                {
                    const float n = (hash2(x, y) - 0.5f) * 0.30f + (vnoise(x / 7.f, y / 7.f) - 0.5f) * 0.30f;
                    al = sstep(0.42f + n, 0.55f + n, v);
                    if (hash2(x / 3, y / 3 + 999) > 0.985f) al *= 0.1f;      // toner holes
                }
                else
                {
                    const float cx = std::floor(x / sp) * sp + sp * 0.5f, cy = std::floor(y / sp) * sp + sp * 0.5f;
                    const float vc = a[(size_t) (jlimit(0, H - 1, (int) cy) * W + jlimit(0, W - 1, (int) cx))];
                    const float r = sp * 0.62f * std::sqrt(jlimit(0.f, 1.f, vc * 1.25f));
                    al = jlimit(0.f, 1.f, r - std::hypot(x - cx, y - cy) + 0.5f);
                }
                if (al > 0.002f) putPremul(bd, x, y, cr, cg, cb, al * ca);
            }
    }
    cache[key] = out;
    return out;
}

void drawInk(Graphics& g, const String& text, const Font& font, Rectangle<int> r, Colour col, int style,
             Justification just = Justification::centredLeft, float opacity = 1.f)
{
    auto& scaled = assets().scaled;
    const String key = text + "|" + String(font.getHeight()) + "|" + font.getTypefaceName() + "|" + String(r.getWidth()) + "x" + String(r.getHeight())
                     + "|" + col.toString() + "|" + String(style) + "|" + String(just.getFlags());
    auto it = scaled.find(key);
    if (it == scaled.end())
    {
        auto big = inkText(text, font, r.getWidth(), r.getHeight(), col, style, just);
        it = scaled.emplace(key, big.rescaled(jmax(1, r.getWidth()), jmax(1, r.getHeight()), Graphics::highResamplingQuality)).first;
    }
    g.setOpacity(opacity);
    g.drawImageAt(it->second, r.getX(), r.getY());
    g.setOpacity(1.f);
}

// ---------------------------------------------------------------- hand-made shapes
Path roughRect(Rectangle<float> r, int seed, float amp)
{
    Path p;
    const float step = 7.f;
    auto jit = [&](float k) { return (hash2((int) k, seed) - 0.5f) * 2.f * amp; };
    int k = 0;
    p.startNewSubPath(r.getX() + jit((float) k++), r.getY() + jit((float) k++));
    for (float x = r.getX() + step; x < r.getRight(); x += step) p.lineTo(x, r.getY() + jit((float) k++));
    for (float y = r.getY(); y < r.getBottom(); y += step) p.lineTo(r.getRight() + jit((float) k++), y);
    for (float x = r.getRight(); x > r.getX(); x -= step) p.lineTo(x, r.getBottom() + jit((float) k++));
    for (float y = r.getBottom(); y > r.getY(); y -= step) p.lineTo(r.getX() + jit((float) k++), y);
    p.closeSubPath();
    return p;
}

void stipple(Graphics& g, Rectangle<float> r, std::function<float(float, float)> density, Colour col, int seed, float perPx = 0.35f)
{
    g.setColour(col);
    const int n = (int) (r.getWidth() * r.getHeight() * perPx);
    for (int i = 0; i < n; ++i)
    {
        const float fx = hash2(i, seed), fy = hash2(seed, i * 7 + 1);
        if (hash2(i * 3 + 5, seed + 11) > density(fx, fy)) continue;
        g.fillRect(r.getX() + fx * r.getWidth(), r.getY() + fy * r.getHeight(), 1.2f, 1.2f);
    }
}

void halftone(Graphics& g, Rectangle<float> r, float sp, std::function<float(float, float)> tone, Colour c)
{
    g.setColour(c);
    for (float y = r.getY() + sp * 0.5f; y < r.getBottom(); y += sp)
        for (float x = r.getX() + sp * 0.5f; x < r.getRight(); x += sp)
        {
            const float tn = jlimit(0.f, 1.f, tone((x - r.getX()) / r.getWidth(), (y - r.getY()) / r.getHeight()));
            const float rad = sp * 0.5f * std::sqrt(tn) * 1.1f;
            if (rad > 0.3f) g.fillEllipse(x - rad, y - rad, rad * 2, rad * 2);
        }
}

// stippled four point star (dice / random)
void drawStar(Graphics& g, Point<float> c, float s, Colour col, bool lit)
{
    for (int i = 0; i < 900; ++i)
    {
        const float ang = hash2(i, 77) * MathConstants<float>::twoPi;
        const float u = hash2(i, 78);
        const float arm = std::pow(std::abs(std::cos(ang * 2.f)), 9.f);           // 4 thin arms
        const float maxr = s * (0.18f + 0.82f * arm);
        const float rr = maxr * std::pow(u, 1.8f);
        g.setColour((lit ? ui::prism(u) : col).withAlpha(0.95f));
        g.fillRect(c.x + std::sin(ang) * rr, c.y - std::cos(ang) * rr, 1.3f, 1.3f);
    }
    g.setColour(col);
    g.fillEllipse(c.x - s * 0.12f, c.y - s * 0.12f, s * 0.24f, s * 0.24f);
}

// eclipse ring: dark disk, prism glow along the value arc (moodboard ring)
void drawEclipse(Graphics& g, Rectangle<float> area, float pos, bool paper, bool hot)
{
    const float rad = jmin(area.getWidth(), area.getHeight()) * 0.5f - 7.f;
    const auto c = area.getCentre();
    const float a0 = -MathConstants<float>::pi * 0.75f, span = MathConstants<float>::pi * 1.5f;
    const int segs = 36;
    const int lit = (int) std::round(pos * segs);
    // glow
    for (int layer = 0; layer < 3; ++layer)
    {
        const float w = layer == 0 ? 12.f : (layer == 1 ? 6.f : 2.4f);
        const float al = layer == 0 ? 0.12f : (layer == 1 ? 0.3f : 1.f);
        for (int i = 0; i < lit; ++i)
        {
            Path p; p.addCentredArc(c.x, c.y, rad, rad, 0, a0 + span * i / segs, a0 + span * (i + 1) / segs + 0.01f, true);
            g.setColour(ui::prism(0.05f + 0.9f * (float) i / segs).withAlpha(al * (hot ? 1.f : 0.85f)));
            g.strokePath(p, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::butt));
        }
    }
    // track
    Path tr; tr.addCentredArc(c.x, c.y, rad, rad, 0, a0, a0 + span, true);
    g.setColour((paper ? ui::ink : ui::cream).withAlpha(0.18f));
    g.strokePath(tr, PathStrokeType(1.f));
    // disk
    const float d = rad - 4.f;
    ColourGradient cg(Colour(0xff1b1726), c.x - d * 0.3f, c.y - d * 0.4f, ui::ink, c.x + d * 0.6f, c.y + d * 0.7f, true);
    g.setGradientFill(cg);
    g.fillEllipse(c.x - d, c.y - d, d * 2, d * 2);
    // pointer
    const float pa = a0 + span * pos;
    g.setColour(ui::cream);
    const float px = c.x + std::sin(pa) * (d - 5.f), py = c.y - std::cos(pa) * (d - 5.f);
    g.fillEllipse(px - 2.5f, py - 2.5f, 5.f, 5.f);
}

String hzLabel(float f)
{
    if (f < 1000.f) return String((int) std::round(f));
    return String(f / 1000.f, f < 10000.f ? 1 : 0) + "k";
}

void drawLock(Graphics& g, Rectangle<float> r, Colour c)
{
    r = r.withSizeKeepingCentre(11, 13);
    g.setColour(c);
    g.fillRect(r.removeFromBottom(7.f));
    Path p; p.addCentredArc(r.getCentreX(), r.getBottom(), 3.4f, 4.4f, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    g.strokePath(p, PathStrokeType(1.6f));
}
} // namespace

// ================================================================== look and feel
StrataLNF::StrataLNF()
{
    setColour(TooltipWindow::backgroundColourId, ui::cream);
    setColour(TooltipWindow::textColourId, ui::ink);
}

// styles: "word" (text only, underline scribble when on), "big" (big ink word),
// "stamp" (rough box), paper=true -> black ink on cream
void StrataLNF::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto style = b.getProperties().getWithDefault("style", "stamp").toString();
    const bool paper = (bool) b.getProperties().getWithDefault("paper", false);
    const bool on = b.getToggleState();
    const Colour fg = paper ? ui::ink : ui::cream;
    auto r = b.getLocalBounds().toFloat();
    const int seed = (int) (r.getWidth() * 13 + r.getHeight() * 7) + b.getButtonText().hashCode() % 97;
    if (style == "stamp")
    {
        auto path = roughRect(r.reduced(2.f), seed, 1.1f);
        if (on) { g.setColour(b.getProperties().getWithDefault("redOn", false) ? ui::red : fg); g.fillPath(path); }
        else { g.setColour(fg.withAlpha(over ? 0.7f : 0.32f)); g.strokePath(path, PathStrokeType(1.2f)); }
    }
    else if (style == "word" && on)
    {
        // marker underline
        Path p; const float y = r.getBottom() - 4.f;
        p.startNewSubPath(r.getX() + 2.f, y + (hash2(seed, 1) - 0.5f) * 2.f);
        for (float x = r.getX() + 8.f; x < r.getRight() - 2.f; x += 6.f) p.lineTo(x, y + (hash2(seed, (int) x) - 0.5f) * 2.5f);
        if (paper) g.setColour(ui::red); else { ColourGradient gr(ui::orange, r.getX(), 0, ui::blue, r.getRight(), 0, false); gr.addColour(0.5, ui::teal); g.setGradientFill(gr); }
        g.strokePath(p, PathStrokeType(2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const auto icon = b.getProperties().getWithDefault("icon", "").toString();
    if (icon == "lock") drawLock(g, r, on ? (paper ? ui::cream : ui::ink) : fg.withAlpha(over ? 0.9f : 0.5f));
    if (icon == "star") drawStar(g, r.getCentre(), jmin(r.getWidth(), r.getHeight()) * 0.5f, fg, over);
}

void StrataLNF::drawButtonText(Graphics& g, TextButton& b, bool over, bool)
{
    if (b.getProperties().getWithDefault("icon", "").toString().isNotEmpty()) return;
    const auto style = b.getProperties().getWithDefault("style", "stamp").toString();
    const bool paper = (bool) b.getProperties().getWithDefault("paper", false);
    const bool on = b.getToggleState();
    const float fs = (float) (double) b.getProperties().getWithDefault("fs", 13.0);
    const Colour fg = paper ? ui::ink : ui::cream;
    auto r = b.getLocalBounds();
    if (style == "big")
    {
        drawInk(g, b.getButtonText(), ui::display(fs), r, fg, 0, Justification::centredLeft, on ? 1.f : (over ? 0.55f : 0.28f));
        return;
    }
    if (style == "stamp")
    {
        const bool redOn = b.getProperties().getWithDefault("redOn", false);
        g.setColour(on ? (redOn ? ui::cream : (paper ? ui::cream : ui::ink)) : fg.withAlpha(over ? 0.95f : 0.6f));
        g.setFont(ui::bold(fs));
        g.drawText(b.getButtonText(), r, Justification::centred, false);
        return;
    }
    g.setFont(on ? ui::bold(fs) : ui::text(fs));
    g.setColour(on ? fg : fg.withAlpha(over ? 0.8f : 0.55f));
    g.drawText(b.getButtonText(), r.withTrimmedBottom(4), Justification::centredLeft, false);
}

void StrataLNF::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider& s)
{
    drawEclipse(g, Rectangle<float>((float) x, (float) y, (float) w, (float) h), pos,
                (bool) s.getProperties().getWithDefault("paper", false), s.isMouseOverOrDragging());
}

// liquid halftone column (STRATI faders)
void StrataLNF::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    auto box = Rectangle<float>((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre(54.f, (float) h);
    const int seed = (int) box.getX();
    g.setColour(ui::cream.withAlpha(0.22f));
    g.strokePath(roughRect(box, seed, 1.4f), PathStrokeType(1.f));
    auto fill = box.reduced(4.f).withTop(pos);
    if (fill.getHeight() > 2)
    {
        const float ph = 0.f; ignoreUnused(s);
        const float fx0 = box.getX() / 40.f;
        halftone(g, fill, 5.f, [=](float fx, float fy) {
            const float l = liquid(fx0 + fx * 1.2f, fy * 3.0f + ph);
            const float drip = 0.5f + 0.5f * std::sin(l * 16.f);
            return (0.25f + 0.75f * drip) * (0.35f + 0.65f * (1.f - fy)); }, ui::cream);
    }
    for (int i = 0; i < 5; ++i)
    {
        g.setColour(ui::prism(i / 4.f).withAlpha(0.9f));
        g.fillRect(box.getX() - 6.f, pos - 4.f + i * 1.6f, box.getWidth() + 12.f, 1.6f);
    }
}

Rectangle<int> StrataLNF::getTooltipBounds(const String& tip, Point<int> pos, Rectangle<int> parent)
{
    const int w = jmin(320, (int) ui::text(13.f).getStringWidthFloat(tip) + 28);
    const int lines = (int) std::ceil(ui::text(13.f).getStringWidthFloat(tip) / (w - 24.f)) + 1;
    const int h = 14 + lines * 17;
    return Rectangle<int>(pos.x + 14, pos.y + 18, w, h).constrainedWithin(parent);
}

void StrataLNF::drawTooltip(Graphics& g, const String& text, int w, int h)
{
    auto r = Rectangle<float>(0, 0, (float) w, (float) h);
    g.setColour(ui::cream); g.fillRect(r);
    tile(g, paperGrain(), r.toNearestInt(), 0.8f);
    g.setColour(ui::ink);
    g.setFont(ui::text(13.f));
    g.drawFittedText(text, r.reduced(12.f, 7.f).toNearestInt(), Justification::centredLeft, 6, 1.f);
}

// ================================================================== Knob
Knob::Knob(AudioProcessorValueTreeState& st, const String& id, const String& cap, std::function<String(float)> f, bool onPaper, const String& tip)
    : caption(cap), fmt(std::move(f)), paper(onPaper)
{
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set("paper", onPaper);
    slider.setTooltip(tip);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(st, id, slider);
    if (auto* p = st.getParameter(id)) slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (r.getWidth() > r.getHeight() * 1.6f) slider.setBounds(r.removeFromLeft(r.getHeight()));
    else { const int sz = jmin(r.getWidth(), r.getHeight() - 32); slider.setBounds(r.removeFromTop(sz).withSizeKeepingCentre(sz, sz)); }
}

void Knob::paint(Graphics& g)
{
    auto r = getLocalBounds();
    const Colour fg = paper ? ui::ink : ui::cream;
    if (r.getWidth() > r.getHeight() * 1.6f) { r.removeFromLeft(r.getHeight() + 4); r = r.withSizeKeepingCentre(r.getWidth(), 34); }
    else r.removeFromTop(slider.getBottom());
    g.setColour(fg); g.setFont(ui::bold(14.f));
    g.drawText(fmt((float) slider.getValue()), r.removeFromTop(17), getWidth() > getHeight() * 1.6f ? Justification::centredLeft : Justification::centred);
    g.setColour(fg.withAlpha(0.55f)); g.setFont(ui::text(11.f));
    g.drawText(caption, r.removeFromTop(15), getWidth() > getHeight() * 1.6f ? Justification::centredLeft : Justification::centred);
}

// ================================================================== DragValue
DragValue::DragValue(AudioProcessorValueTreeState& s, std::function<String()> id, std::function<String(int)> f)
    : st(s), pid(std::move(id)), fmt(std::move(f))
{
    setMouseCursor(MouseCursor::UpDownResizeCursor);
}
RangedAudioParameter* DragValue::param() const { return st.getParameter(pid()); }
int DragValue::current() const
{
    if (auto* p = param()) { auto r = p->getNormalisableRange(); return (int) std::lround(p->convertFrom0to1(p->getValue()) - r.start); }
    return 0;
}
void DragValue::setIndex(int i)
{
    if (auto* p = param())
    {
        auto r = p->getNormalisableRange();
        const int maxI = (int) std::lround(r.end - r.start);
        p->setValueNotifyingHost(p->convertTo0to1(r.start + (float) jlimit(0, maxI, i)));
        repaint();
    }
}
void DragValue::paint(Graphics& g)
{
    auto r = getLocalBounds();
    const String t = fmt(current());
    g.setColour(dragging ? ui::orange : colour);
    g.setFont(font);
    if (showArrows)
    {
        auto ar = r.removeFromRight(14);
        g.setColour(colour.withAlpha(dragging ? 0.9f : 0.35f));
        g.setFont(ui::text(12.f));
        g.drawText(String::fromUTF8("↕"), ar, Justification::centred);
        g.setColour(dragging ? ui::orange : colour);
        g.setFont(font);
    }
    g.drawText(t, r, just, true);
}
void DragValue::mouseDown(const MouseEvent&) { startIdx = current(); dragging = true; if (auto* p = param()) p->beginChangeGesture(); repaint(); }
void DragValue::mouseDrag(const MouseEvent& e) { setIndex(startIdx - (int) std::round(e.getDistanceFromDragStartY() / 14.f)); }
void DragValue::mouseUp(const MouseEvent&) { dragging = false; if (auto* p = param()) p->endChangeGesture(); repaint(); }
void DragValue::mouseDoubleClick(const MouseEvent&) { if (auto* p = param()) { p->setValueNotifyingHost(p->getDefaultValue()); repaint(); } }
void DragValue::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w)
{
    wheelAcc += w.deltaY * 8.f;
    if (std::abs(wheelAcc) >= 1.f) { setIndex(current() + (wheelAcc > 0 ? 1 : -1)); wheelAcc = 0.f; }
}

// ================================================================== spectrum
SpectrumView::SpectrumView(StrataProcessor& p) : proc(p) { smooth.fill(-120.f); }

float SpectrumView::freqToX(float f) const { return plot.getX() + plot.getWidth() * (std::log10(jlimit(20.f, 20000.f, f)) - std::log10(20.f)) / 3.f; }
float SpectrumView::xToFreq(float x) const { return 20.f * std::pow(10.f, 3.f * (x - plot.getX()) / plot.getWidth()); }
void SpectrumView::sortedX(float* xs) const
{
    for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
}

void SpectrumView::tick()
{
    for (int i = 0; i < StrataProcessor::kSpecBins; ++i)
    {
        const float v = proc.spectrum[(size_t) i].load();
        smooth[(size_t) i] = v > smooth[(size_t) i] ? v : smooth[(size_t) i] - 1.0f;
    }
    ++frame;
    repaint();
}

void SpectrumView::paint(Graphics& g)
{
    g.setImageResamplingQuality(Graphics::lowResamplingQuality);
    plot = getLocalBounds().toFloat().withTrimmedBottom(24.f);
    float xs[4]; sortedX(xs);
    const float edges[6] = { plot.getX(), freqToX(xs[0]), freqToX(xs[1]), freqToX(xs[2]), freqToX(xs[3]), plot.getRight() };

    // band zones: giant halftone numbers, selected one glows
    for (int b = 0; b < 5; ++b)
    {
        auto z = Rectangle<float>(edges[b], plot.getY(), edges[b + 1] - edges[b], plot.getHeight());
        if (b == selected)
        {
            ColourGradient gl(ui::bandColour(b).withAlpha(0.18f), z.getCentreX(), z.getBottom(), ui::bandColour(b).withAlpha(0.f), z.getCentreX(), z.getY(), false);
            g.setGradientFill(gl); g.fillRect(z);
        }
        const int nh = (int) jmin(220.f, plot.getHeight() * 0.85f);
        auto nr = Rectangle<int>((int) z.getCentreX() - 70, (int) plot.getY() + 6, 140, nh);
        if (z.getWidth() > 30)
            drawInk(g, String(b + 1), ui::display((float) nh), nr, (b == selected ? ui::bandColour(b) : ui::cream), 1, Justification::centred, b == selected ? 0.32f : 0.10f);
    }

    // stipple spectrum (grain wave), with a few chromatic grains
    const int W = (int) plot.getWidth(), H = (int) plot.getHeight();
    if (stip.getWidth() != W || stip.getHeight() != H) stip = Image(Image::ARGB, W, H, true);
    const int n = StrataProcessor::kSpecBins;
    std::vector<float> top((size_t) W);
    for (int x = 0; x < W; ++x)
    {
        const float fi = jlimit(0.f, (float) n - 1.001f, ((float) x / (float) W) * n - 0.5f);
        const int i0 = (int) fi; const float t = fi - (float) i0;
        const float db = smooth[(size_t) i0] * (1 - t) + smooth[(size_t) i0 + 1] * t;
        top[(size_t) x] = (float) H - (float) H * 0.9f * jlimit(0.f, 1.f, (db + 96.f) / 96.f);
    }
    {
        Image::BitmapData bd(stip, Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y) std::memset(bd.getLinePointer(y), 0, (size_t) (W * bd.pixelStride));
        const int fr = frame / 2;
        for (int x = 0; x < W; x += 2)
        {
            const float tp = top[(size_t) x];
            const int count = (int) ((H - tp) * 0.55f);
            for (int k = 0; k < count; ++k)
            {
                const float u = hash2(x * 131 + k, fr);
                const float depth = -std::log(1.f - u * 0.999f) * H * 0.16f;
                const int yy = (int) (tp + depth);
                const int xx = x + (int) (hash2(k, x + fr) * 2.f);
                if (yy < 0 || yy >= H || xx >= W) continue;
                const float c = hash2(xx, yy + fr);
                float r = 0.94f, gg = 0.91f, bb = 0.85f;
                if (c > 0.985f) { r = 1.f; gg = 0.30f; bb = 0.18f; } else if (c < 0.012f) { r = 0.3f; gg = 0.45f; bb = 1.f; }
                auto* px = (PixelARGB*) bd.getPixelPointer(xx, yy);
                px->setARGB(235, (uint8) (r * 235), (uint8) (gg * 235), (uint8) (bb * 235));
            }
        }
    }
    g.setOpacity(1.f);
    g.drawImageAt(stip, (int) plot.getX(), (int) plot.getY());

    // rainbow ribbon riding the contour
    {
        Path base;
        for (int x = 0; x < W; x += 6)
        {
            const float yy = plot.getY() + top[(size_t) x] - 13.f;
            if (x == 0) base.startNewSubPath(plot.getX() + x, yy); else base.lineTo(plot.getX() + x, yy);
        }
        g.setColour(ui::orange.withAlpha(0.10f));
        g.strokePath(base, PathStrokeType(14.f, PathStrokeType::curved, PathStrokeType::rounded));
        for (int i = 0; i < 6; ++i)
        {
            g.setColour(ui::prism(i / 5.f).withAlpha(0.85f));
            g.strokePath(base, PathStrokeType(1.6f), AffineTransform::translation(0.f, 5.f - i * 2.2f));
        }
    }

    // dividers: shaky hairlines + eclipse handle + Hz
    for (int i = 1; i <= 4; ++i)
    {
        const float x = edges[i];
        Path l; l.startNewSubPath(x, plot.getY());
        for (float y = plot.getY(); y < plot.getBottom(); y += 9.f) l.lineTo(x + (hash2(i, (int) y) - 0.5f) * 2.4f, y);
        g.setColour(ui::cream.withAlpha(0.45f)); g.strokePath(l, PathStrokeType(1.f));
        const auto hc = Point<float>(x, plot.getY() + plot.getHeight() * 0.55f);
        auto* handle = assets().specHandle;
        const int hi = dragging == i - 1 ? 1 : 0;
        if (! handle[hi].isValid())
        {
            handle[hi] = Image(Image::ARGB, 30, 30, true);
            Graphics hg(handle[hi]);
            drawEclipse(hg, Rectangle<float>(0, 0, 30, 30), 1.f, false, hi == 1);
        }
        g.setOpacity(1.f);
        g.drawImageAt(handle[hi], (int) hc.x - 15, (int) hc.y - 15);
        g.setColour(ui::cream); g.setFont(ui::bold(13.f));
        g.drawText(hzLabel(xs[i - 1]) + " Hz", (int) x + 18, (int) hc.y - 9, 80, 18, Justification::centredLeft);
    }

    // axis
    g.setFont(ui::text(11.f)); g.setColour(ui::cream.withAlpha(0.5f));
    const float freqs[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    for (auto f : freqs)
        g.drawText(f >= 1000 ? String((int) f / 1000) + "k" : String((int) f),
                   Rectangle<float>(freqToX(f) + 3.f, plot.getBottom() + 5.f, 50.f, 15.f).toNearestInt(), Justification::left);
    g.drawText("Hz", Rectangle<float>(plot.getRight() - 30.f, plot.getBottom() + 5.f, 30.f, 15.f).toNearestInt(), Justification::right);
}

int SpectrumView::handleAt(Point<float> p) const
{
    for (int i = 0; i < 4; ++i)
    {
        const float x = freqToX(proc.apvts.getRawParameterValue(ids::xover(i))->load());
        if (std::abs(p.x - x) < 14.f && plot.contains(p)) return i;
    }
    return -1;
}
void SpectrumView::mouseMove(const MouseEvent& e) { setMouseCursor(handleAt(e.position) >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor); }
void SpectrumView::mouseDown(const MouseEvent& e)
{
    dragging = handleAt(e.position);
    if (dragging >= 0) { if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->beginChangeGesture(); return; }
    const float f = xToFreq(e.position.x);
    float xs[4]; sortedX(xs);
    int b = 0; while (b < 4 && f >= xs[b]) ++b;
    if (onBandClicked) onBandClicked(b);
}
void SpectrumView::mouseDrag(const MouseEvent& e)
{
    if (dragging < 0) return;
    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    const float lo = dragging > 0 ? xs[dragging - 1] * 1.15f : 40.f;
    const float hi = dragging < 3 ? xs[dragging + 1] / 1.15f : 18000.f;
    if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->setValueNotifyingHost(prm->convertTo0to1(jlimit(lo, hi, xToFreq(e.position.x))));
    repaint();
}
void SpectrumView::mouseUp(const MouseEvent&)
{
    if (dragging >= 0) if (auto* prm = proc.apvts.getParameter(ids::xover(dragging))) prm->endChangeGesture();
    dragging = -1;
}

// ================================================================== band column
BandColumn::BandColumn(StrataProcessor& p, int b)
    : proc(p), band(b),
      value(p.apvts, [this] { return mainParam(); }, [this](int i)
      {
          switch ((int) proc.apvts.getRawParameterValue(ids::band(band, "mode"))->load())
          {
              case strata::Speed:   return labels::speedLabels()[i];
              case strata::Layers:  return "+" + String(i) + "/8";
              case strata::Slicer:  return labels::patterns()[i];
              case strata::Stutter: return labels::stutters()[i];
              case strata::Scratch: return labels::scratches()[i];
              default: return String();
          }
      })
{
    const StringArray tips {
        String::fromUTF8("VELOCITÀ: la fascia suona più lenta, più veloce o al contrario, senza cambiare intonazione."),
        "STRATI: la fascia arriva in ritardo di qualche ottavo, sempre a tempo.",
        "SLICER: la battuta viene tagliata in 8 fette che la fascia suona in un altro ordine.",
        "STUTTER: la fascia ripete un frammento all'inizio di ogni battuta.",
        "SCRATCH: la testina della fascia va avanti e indietro come un vinile." };
    const auto names = StringArray { String::fromUTF8("velocità"), "strati", "slicer", "stutter", "scratch" };
    for (int m = 0; m < 5; ++m)
    {
        auto* c = modes.add(new TextButton(names[m]));
        c->getProperties().set("style", "word"); c->getProperties().set("fs", 14.0);
        c->setTooltip(tips[m]);
        c->onClick = [this, m]
        {
            if (auto* prm = proc.apvts.getParameter(ids::band(band, "mode"))) prm->setValueNotifyingHost(prm->convertTo0to1((float) m));
            if (onSelect) onSelect(band);
        };
        addAndMakeVisible(c);
    }
    value.setTooltip(String::fromUTF8("Trascina su/giù (o usa la rotella) per cambiare il valore. Doppio clic: valore iniziale."));
    addAndMakeVisible(value);
    rate = std::make_unique<DragValue>(p.apvts, [this] { return ids::band(band, "scrDepth"); }, [](int i) { return String(10 + i) + " ms"; });
    rate->font = ui::bold(15.f); rate->colour = ui::cream.withAlpha(0.8f);
    rate->setTooltip(String::fromUTF8("Profondità dello scratch: quanto la testina si allontana. Trascina su/giù."));
    addChildComponent(*rate);

    knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    knob.setTooltip("Volume della fascia (doppio clic: 0 dB).");
    knob.onDragStart = [this] { if (onSelect) onSelect(band); };
    addAndMakeVisible(knob);
    knobAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.apvts, ids::band(band, "gain"), knob);
    knob.setDoubleClickReturnValue(true, 0.0);

    for (auto* bt : { &muteBtn, &soloBtn, &lockBtn }) { bt->setClickingTogglesState(true); bt->getProperties().set("fs", 12.0); addAndMakeVisible(bt); }
    lockBtn.getProperties().set("icon", "lock");
    muteBtn.setTooltip("Mute: spegne questa fascia.");
    soloBtn.setTooltip("Solo: senti solo questa fascia (anche i suoi transienti).");
    lockBtn.setTooltip("Blocca la fascia: il dado non la cambia.");
    revBtn.setClickingTogglesState(true); revBtn.getProperties().set("fs", 12.0); addAndMakeVisible(revBtn);
    revBtn.setTooltip("Reverse: la fascia suona al contrario (la battuta precedente, all'indietro), sopra qualsiasi modalità.");
    revAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, ids::band(band, "rev"), revBtn);
    oct = std::make_unique<DragValue>(p.apvts, [this] { return ids::band(band, "oct"); }, [](int i) { return "ott " + labels::octaves()[i]; });
    oct->font = ui::bold(14.f);
    oct->setTooltip(String::fromUTF8("Ottava della fascia: sposta il suono di questa fascia di una o due ottave su o giù. Trascina su/giù, doppio clic = 0."));
    addAndMakeVisible(*oct);
    muteAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, ids::band(band, "mute"), muteBtn);
    soloAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, ids::band(band, "solo"), soloBtn);
    refresh();
}

String BandColumn::mainParam() const
{
    switch ((int) proc.apvts.getRawParameterValue(ids::band(band, "mode"))->load())
    {
        case strata::Layers:  return ids::band(band, "offset");
        case strata::Slicer:  return ids::band(band, "pattern");
        case strata::Stutter: return ids::band(band, "stutter");
        case strata::Scratch: return ids::band(band, "scrRate");
        default: return ids::band(band, "speed");
    }
}

void BandColumn::refresh()
{
    auto v = [this](const char* n) { return proc.apvts.getRawParameterValue(ids::band(band, n))->load(); };
    const int mode = (int) v("mode");
    for (int m = 0; m < modes.size(); ++m) modes[m]->setToggleState(m == mode, dontSendNotification);
    rate->setVisible(mode == strata::Scratch);
    int64 h = mode;
    for (auto n : { "speed", "offset", "pattern", "stutter", "scrRate", "scrDepth", "gain", "mute", "solo", "rev", "oct" }) h = h * 31 + (int64) (v(n) * 100);
    for (int i = 0; i < 4; ++i) h = h * 31 + (int64) proc.apvts.getRawParameterValue(ids::xover(i))->load();
    h = h * 31 + (selected ? 1 : 0) + proc.apvts.getRawParameterValue(ids::cycle)->load() * 7;
    if (h != lastHash) { lastHash = h; value.repaint(); rate->repaint(); repaint(); }
}

void BandColumn::resized()
{
    auto r = getLocalBounds().reduced(10, 6);
    r.removeFromTop(62);
    auto mid = r.removeFromTop(106);
    auto words = mid.removeFromLeft(84);
    for (int m = 0; m < modes.size(); ++m) modes[m]->setBounds(words.getX(), words.getY() + m * 21, 84, 21);
    mapArea = mid.withTrimmedLeft(8).reduced(0, 6);
    r.removeFromTop(8);
    auto row = r.removeFromTop(66);
    knob.setBounds(row.removeFromRight(66));
    value.setBounds(row.removeFromTop(38));
    rate->setBounds(row.removeFromTop(24).withWidth(110));
    r.removeFromTop(24);
    auto btns = r.removeFromTop(28);
    muteBtn.setBounds(btns.removeFromLeft(28)); btns.removeFromLeft(4);
    soloBtn.setBounds(btns.removeFromLeft(28)); btns.removeFromLeft(4);
    lockBtn.setBounds(btns.removeFromLeft(28)); btns.removeFromLeft(8);
    revBtn.setBounds(btns.removeFromLeft(40)); btns.removeFromLeft(6);
    oct->setBounds(btns);
}

void BandColumn::paint(Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const Colour bc = ui::bandColour(band);
    if (selected)
    {
        ColourGradient gl(bc.withAlpha(0.18f), b.getCentreX(), b.getY() + 40, bc.withAlpha(0.f), b.getCentreX(), b.getBottom() + 60, true);
        g.setGradientFill(gl); g.fillEllipse(b.expanded(10.f, 0.f));
        tile(g, darkGrain(), b.toNearestInt(), 0.9f);
    }
    // number + range
    drawInk(g, String(band + 1), ui::display(70.f), Rectangle<int>(8, -6, 70, 78), selected ? bc : ui::cream, 0);
    float xs[4]; for (int i = 0; i < 4; ++i) xs[i] = proc.apvts.getRawParameterValue(ids::xover(i))->load();
    std::sort(xs, xs + 4);
    const float lo = band == 0 ? 20.f : xs[band - 1], hi = band == 4 ? 20000.f : xs[band];
    g.setColour(ui::cream); g.setFont(ui::bold(15.f));
    g.drawText(hzLabel(lo) + String::fromUTF8(" – ") + hzLabel(hi), 74, 14, getWidth() - 82, 18, Justification::centredRight);
    g.setColour(ui::cream.withAlpha(0.5f)); g.setFont(ui::text(11.f));
    g.drawText("Hz", 74, 32, getWidth() - 82, 14, Justification::centredRight);

    // playhead map as stipple columns
    strata::Settings s;
    auto v = [this](const char* n) { return proc.apvts.getRawParameterValue(ids::band(band, n))->load(); };
    auto& bs = s.band[0];
    bs.mode = (int) v("mode"); bs.speed = labels::speedValues()[(size_t) jlimit(0, 12, (int) v("speed"))];
    bs.offsetEighths = (int) v("offset"); bs.pattern = (int) v("pattern"); bs.stutterIdx = (int) v("stutter");
    bs.scratchIdx = (int) v("scrRate"); bs.scratchDepthMs = v("scrDepth"); bs.reverse = v("rev") > 0.5f;
    const int cyc[4] = { 1, 2, 4, 8 };
    s.cycleBars = cyc[jlimit(0, 3, (int) proc.apvts.getRawParameterValue(ids::cycle)->load())];
    const double bpm = proc.hostBpm.load(), bar = 4.0, t0 = 64.0;
    const int steps = 16;
    const float gap = 2.f, bw = ((float) mapArea.getWidth() - gap * (steps - 1)) / steps;
    double srcs[16], mn = 1e9, mx = -1e9;
    for (int i = 0; i < steps; ++i)
    {
        srcs[i] = strata::sourcePosition(bs, s, t0 + (i + 0.5) * bar / steps, bpm) - t0;
        mn = std::min(mn, srcs[i]); mx = std::max(mx, srcs[i]);
    }
    mn = std::min(mn, -0.25); mx = std::max(mx, mn + bar * 0.5);
    for (int i = 0; i < steps; ++i)
    {
        const float rel = (float) jlimit(0.06, 1.0, 0.1 + 0.9 * (srcs[i] - mn) / (mx - mn));
        const float h = rel * (float) mapArea.getHeight();
        auto col = Rectangle<float>((float) mapArea.getX() + i * (bw + gap), (float) mapArea.getBottom() - h, bw, h);
        stipple(g, col, [](float, float fy) { return 0.25f + 0.75f * (1.f - fy); }, ui::cream, band * 100 + i, 0.8f);
        g.setColour(ui::prism((float) i / 15.f)); g.fillRect(col.getX(), col.getY() - 1.5f, col.getWidth(), 1.5f);
    }
    g.setColour(ui::cream.withAlpha(0.5f)); g.setFont(ui::text(10.f));
    g.drawText("dove legge, in una battuta", mapArea.getX(), mapArea.getBottom() + 2, mapArea.getWidth(), 13, Justification::centredLeft);

    // knob caption
    const float gdb = v("gain");
    g.setColour(ui::cream); g.setFont(ui::bold(13.f));
    g.drawText(gdb <= -59.9f ? String::fromUTF8("−∞") : (gdb > 0 ? "+" : "") + String(gdb, 1) + " dB", knob.getX() - 10, knob.getBottom() - 4, knob.getWidth() + 20, 16, Justification::centred);
    g.setColour(ui::cream.withAlpha(0.5f)); g.setFont(ui::text(10.f));
    g.drawText("volume", knob.getX() - 10, knob.getBottom() + 11, knob.getWidth() + 20, 13, Justification::centred);
}

void BandColumn::mouseDown(const MouseEvent&) { if (onSelect) onSelect(band); }

// ================================================================== TIME page
TimePage::TimePage(StrataProcessor& p) : proc(p), spectrum(p)
{
    addAndMakeVisible(spectrum);
    spectrum.onBandClicked = [this](int b) { select(b); };
    for (int b = 0; b < 5; ++b)
    {
        auto* c = columns.add(new BandColumn(p, b));
        c->onSelect = [this](int bb) { select(bb); };
        addAndMakeVisible(c);
    }
    select(1);
}

void TimePage::select(int b)
{
    sel = b;
    spectrum.selected = b;
    for (int i = 0; i < columns.size(); ++i) { columns[i]->selected = (i == b); columns[i]->refresh(); }
    spectrum.repaint();
}

void TimePage::resized()
{
    spectrum.setBounds(24, 8, 1152, 318);
    const float angles[5] = { -0.7f, 0.45f, -0.25f, 0.6f, -0.5f };
    const int w = 226;
    for (int b = 0; b < 5; ++b)
    {
        auto* c = columns[b];
        c->setBounds(24 + b * (w + 5), 338, w, 300);
        ignoreUnused(angles);
    }
}

void TimePage::paint(Graphics&) {}
void TimePage::tick() { spectrum.tick(); for (auto* c : columns) c->refresh(); }
std::array<bool, 5> TimePage::locks() const { std::array<bool, 5> l {}; for (int i = 0; i < 5; ++i) l[(size_t) i] = columns[i]->locked(); return l; }

// ================================================================== MATTER: cards
Card::Card(StrataProcessor& p, const String& t, const String& l, const String& on, float angleDeg, int sd)
    : proc(p), angle(angleDeg), title(t), layers(l), onId(on), seed(sd)
{
    onBtn.setClickingTogglesState(true);
    onBtn.getProperties().set("paper", true); onBtn.getProperties().set("redOn", true); onBtn.getProperties().set("fs", 13.0);
    onBtn.setTooltip("Accende / spegne il modulo.");
    onBtn.onClick = [this] { repaint(); };
    addAndMakeVisible(onBtn);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, on, onBtn);
    setBufferedToImage(true);   // rotated paper is drawn once and reused
}
bool Card::isOn() const { return proc.apvts.getRawParameterValue(onId)->load() > 0.5f; }
void Card::setChoice(const String& id, int v) { if (auto* prm = proc.apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1((float) v)); repaint(); }

void Card::paint(Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(6.f);
    // shadow + torn paper
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillPath(roughRect(r.translated(6.f, 8.f), seed + 1, 2.5f));
    auto paper = roughRect(r, seed, 2.2f);
    g.setColour(ui::cream); g.fillPath(paper);
    {
        Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(paper);
        // maroon liquid stain in a corner (moodboard marble)
        halftone(g, Rectangle<float>(r.getRight() - 150.f, r.getBottom() - 110.f, 160.f, 120.f), 5.f, [this](float fx, float fy) {
            const float l = liquid(fx * 1.5f + seed, fy * 1.2f);
            return std::pow(0.5f + 0.5f * std::sin(l * 14.f), 3.f) * (fx * fy); }, ui::maroon.withAlpha(0.45f));
        tile(g, paperGrain(), r.toNearestInt(), 1.f);
    }
    auto head = getLocalBounds().reduced(20, 14).removeFromTop(40);
    drawInk(g, title, ui::display(32.f), head.withWidth(getWidth() - 120), ui::ink, 0);
    g.setColour(ui::ink.withAlpha(0.55f)); g.setFont(ui::text(11.f));
    const int tw = (int) ui::display(32.f).getStringWidthFloat(title);
    g.drawText(layers, head.withTrimmedLeft(tw + 12).withWidth(120), Justification::centredLeft);
    paintBody(g);
    if (! isOn())
    {
        g.setColour(ui::ink.withAlpha(0.28f));
        g.fillPath(paper);
    }
}

namespace
{
TextButton* word(Component& parent, OwnedArray<TextButton>& arr, const String& text, float fs, bool paper)
{
    auto* b = arr.add(new TextButton(text));
    b->getProperties().set("style", "word"); b->getProperties().set("fs", fs); b->getProperties().set("paper", paper);
    parent.addAndMakeVisible(b);
    return b;
}

struct IntonaCard : public Card
{
    struct Keys : public Component, public SettableTooltipClient
    {
        explicit Keys(StrataProcessor& p) : proc(p) {}
        void paint(Graphics& g) override
        {
            const int root = (int) proc.apvts.getRawParameterValue("intona_root")->load();
            const auto& ch = strata::chordTable()[(size_t) jlimit(0, 7, (int) proc.apvts.getRawParameterValue("intona_chord")->load())];
            const float w = (float) getWidth() / 12.f;
            for (int i = 0; i < 12; ++i)
            {
                auto r = Rectangle<float>(i * w + 1.f, 0, w - 2.f, (float) getHeight());
                const int pc = ((i - root) % 12 + 12) % 12;
                const bool on = ch[(size_t) pc];
                if (on) { g.setColour(i == root ? ui::red : ui::ink); g.fillPath(roughRect(r, i * 7, 0.8f)); }
                else { g.setColour(ui::ink.withAlpha(0.35f)); g.strokePath(roughRect(r, i * 7, 0.8f), PathStrokeType(1.f)); }
                g.setColour(on ? ui::cream : ui::ink.withAlpha(0.6f)); g.setFont(ui::bold(11.f));
                g.drawText(labels::notes()[i], r.removeFromBottom(18.f).toNearestInt(), Justification::centred);
            }
        }
        void mouseUp(const MouseEvent& e) override
        {
            const int i = jlimit(0, 11, (int) (e.position.x / ((float) getWidth() / 12.f)));
            if (auto* prm = proc.apvts.getParameter("intona_root")) prm->setValueNotifyingHost(prm->convertTo0to1((float) i));
            if (auto* c = findParentComponentOfClass<Card>()) c->repaint();
        }
        StrataProcessor& proc;
    };
    IntonaCard(StrataProcessor& p) : Card(p, "INTONA", "T . N", "intona_on", -1.4f, 11), keys(p)
    {
        keys.setTooltip("Clicca un tasto per scegliere la tonica. I tasti neri pieni sono le note dell'accordo.");
        addAndMakeVisible(keys);
        const auto cn = StringArray { "mag", "min", "min7", "maj7", "5", "sus4", "scala min", "scala mag" };
        for (int i = 0; i < cn.size(); ++i)
        {
            auto* b = word(*this, chips, cn[i], 13.0f, true);
            b->setTooltip("Accordo o scala su cui accordare il suono.");
            b->onClick = [this, i] { setChoice("intona_chord", i); };
        }
        oct = std::make_unique<DragValue>(p.apvts, [] { return String("intona_oct"); }, [](int i) { return "ottava " + labels::octaves()[i]; });
        oct->font = ui::bold(15.f); oct->colour = ui::ink;
        oct->setTooltip(String::fromUTF8("Sposta il suono intonato di una o due ottave su o giù. Trascina su/giù, doppio clic = 0."));
        addAndMakeVisible(*oct);
        strength = std::make_unique<Knob>(p.apvts, "intona_str", "forza", [](float v) { return String((int) v) + "%"; }, true,
                                          "Quanto il suono viene tirato sulle note dell'accordo.");
        addAndMakeVisible(*strength);
    }
    void resized() override
    {
        auto b = body();
        keys.setBounds(b.removeFromTop(56));
        b.removeFromTop(8);
        for (int i = 0; i < chips.size(); ++i) chips[i]->setBounds(b.getX() + (i % 4) * 58, b.getY() + (i / 4) * 24, i >= 6 ? 76 : 56, 24);
        strength->setBounds(b.getRight() - 78, b.getBottom() - 92, 78, 92);
        oct->setBounds(b.getX(), b.getBottom() - 84, 120, 24);
        onBtn.setBounds(getWidth() - 74, 22, 50, 28);
    }
    void paintBody(Graphics& g) override
    {
        const int root = (int) proc.apvts.getRawParameterValue("intona_root")->load(), chord = (int) proc.apvts.getRawParameterValue("intona_chord")->load();
        for (int i = 0; i < chips.size(); ++i) chips[i]->setToggleState(i == chord, dontSendNotification);
        auto b = body();
        drawInk(g, labels::notes()[root] + labels::chordSuffix()[chord], ui::italic(40.f), Rectangle<int>(b.getX(), b.getBottom() - 56, 170, 56), ui::ink, 0);
    }
    Keys keys;
    OwnedArray<TextButton> chips;
    std::unique_ptr<Knob> strength;
    std::unique_ptr<DragValue> oct;
};

struct MirrorCard : public Card
{
    MirrorCard(StrataProcessor& p) : Card(p, "SPECCHIO", "T . N . X", "mirror_on", 1.1f, 23)
    {
        pivot = std::make_unique<Knob>(p.apvts, "mirror_pivot", "pivot", [](float v) { return String((int) v) + " Hz"; }, true,
                                       "Il punto attorno a cui lo spettro si ribalta: sotto diventa sopra.");
        mix = std::make_unique<Knob>(p.apvts, "mirror_mix", "mix", [](float v) { return String((int) v) + "%"; }, true, "Quanto suono ribaltato mescolare all'originale.");
        addAndMakeVisible(*pivot); addAndMakeVisible(*mix);
    }
    void resized() override
    {
        auto b = body();
        mix->setBounds(b.getRight() - 78, b.getBottom() - 92, 78, 92);
        pivot->setBounds(b.getRight() - 160, b.getBottom() - 92, 78, 92);
        onBtn.setBounds(getWidth() - 74, 22, 50, 28);
    }
    void paintBody(Graphics& g) override
    {
        auto b = body().toFloat();
        auto area = b.removeFromTop(110.f);
        const float piv = proc.apvts.getRawParameterValue("mirror_pivot")->load();
        const float px = area.getX() + area.getWidth() * (std::log10(piv) - std::log10(20.f)) / 3.f;
        // original (faint stipple) and mirrored (solid stipple)
        stipple(g, area, [](float fx, float fy) { return fy > 1.f - 0.85f * std::exp(-std::pow((fx - 0.22f) / 0.13f, 2.f)) ? 0.25f : 0.f; }, ui::ink, 3, 0.9f);
        const float pf = (px - area.getX()) / area.getWidth();
        stipple(g, area, [pf](float fx, float fy) { const float mfx = 2.f * pf - fx; return fy > 1.f - 0.85f * std::exp(-std::pow((mfx - 0.22f) / 0.13f, 2.f)) ? 0.9f : 0.f; }, ui::ink, 4, 0.9f);
        g.setColour(ui::red); g.fillRect(px - 1.f, area.getY(), 2.f, area.getHeight());
        g.setColour(ui::ink); g.setFont(ui::text(12.f));
        g.drawText(String::fromUTF8("grave ↔ acuto"), b.removeFromTop(20.f).toNearestInt(), Justification::centredLeft);
    }
    std::unique_ptr<Knob> pivot, mix;
};

struct CascCard : public Card
{
    CascCard(StrataProcessor& p) : Card(p, "CASCATA", "T . N", "casc_on", -0.8f, 37)
    {
        ms = std::make_unique<Knob>(p.apvts, "casc_ms", "tempo", [](float v) { return String((int) v) + " ms"; }, true, "Il ritardo massimo della cascata.");
        fb = std::make_unique<Knob>(p.apvts, "casc_fb", "feedback", [](float v) { return String((int) v) + "%"; }, true, "Quante ripetizioni: più alto = code più lunghe.");
        mx = std::make_unique<Knob>(p.apvts, "casc_mix", "mix", [](float v) { return String((int) v) + "%"; }, true, "Quanta cascata aggiungere.");
        for (auto* k : { ms.get(), fb.get(), mx.get() }) addAndMakeVisible(k);
        auto* a = word(*this, dirs, "acuti dopo", 13.f, true); a->setTooltip("I bassi arrivano subito, gli acuti cadono dopo."); a->onClick = [this] { setChoice("casc_dir", 0); };
        auto* b = word(*this, dirs, "bassi dopo", 13.f, true); b->setTooltip("Gli acuti arrivano subito, i bassi cadono dopo."); b->onClick = [this] { setChoice("casc_dir", 1); };
    }
    void resized() override
    {
        auto b = body();
        dirs[0]->setBounds(b.getX(), b.getY() + 100, 84, 24);
        dirs[1]->setBounds(b.getX() + 92, b.getY() + 100, 84, 24);
        int x = b.getRight() - 3 * 74;
        for (auto* k : { ms.get(), fb.get(), mx.get() }) { k->setBounds(x, b.getBottom() - 92, 74, 92); x += 74; }
        onBtn.setBounds(getWidth() - 74, 22, 50, 28);
    }
    void paintBody(Graphics& g) override
    {
        const bool high = proc.apvts.getRawParameterValue("casc_dir")->load() < 0.5f;
        for (int i = 0; i < 2; ++i) dirs[i]->setToggleState((i == 0) == high, dontSendNotification);
        auto area = body().toFloat().removeFromTop(94.f);
        const float amt = proc.apvts.getRawParameterValue("casc_ms")->load() / 1000.f;
        const float fbk = proc.apvts.getRawParameterValue("casc_fb")->load() / 95.f;
        stipple(g, area, [=](float fx, float fy) {
            const float x = high ? fx : 1.f - fx;
            const float d = std::pow(x, 0.8f) * amt;
            return (1.f - fy) < (0.06f + 0.94f * d) ? (0.35f + 0.65f * fbk) : 0.f; }, ui::ink, 9, 1.0f);
    }
    std::unique_ptr<Knob> ms, fb, mx;
    OwnedArray<TextButton> dirs;
};

struct DadiCard : public Card
{
    struct Steps : public Component, public SettableTooltipClient
    {
        explicit Steps(StrataProcessor& p) : proc(p)
        {
            setTooltip(String::fromUTF8("Ogni casella è un sedicesimo. Trascina su/giù per cambiare la mutazione, tasto destro per bloccarla, doppio clic per tornare all'originale."));
            setMouseCursor(MouseCursor::UpDownResizeCursor);
        }
        int cellAt(float x) const { return jlimit(0, 15, (int) (x / ((float) getWidth() / 16.f))); }
        String id(int i) const { return "dadi_s" + String(i + 1); }
        int op(int i) const { return (int) proc.apvts.getRawParameterValue(id(i))->load(); }
        void setOp(int i, int v) { if (auto* prm = proc.apvts.getParameter(id(i))) prm->setValueNotifyingHost(prm->convertTo0to1((float) jlimit(0, strata::NumDadiOps - 1, v))); repaint(); }
        void mouseDown(const MouseEvent& e) override
        {
            cell = cellAt(e.position.x); start = op(cell);
            if (e.mods.isPopupMenu() || e.mods.isAltDown()) { proc.dadiLocks[(size_t) cell] = ! proc.dadiLocks[(size_t) cell].load(); cell = -1; repaint(); }
        }
        void mouseDrag(const MouseEvent& e) override { if (cell >= 0) setOp(cell, start - (int) std::round(e.getDistanceFromDragStartY() / 14.f)); }
        void mouseDoubleClick(const MouseEvent& e) override { setOp(cellAt(e.position.x), 0); }
        void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) override
        {
            acc += w.deltaY * 8.f;
            if (std::abs(acc) >= 1.f) { const int c = cellAt(e.position.x); setOp(c, op(c) + (acc > 0 ? 1 : -1)); acc = 0.f; }
        }
        void paint(Graphics& g) override
        {
            const float gap = 5.f, w = ((float) getWidth() - gap * 15.f) / 16.f;
            const int playing = proc.dadiStep.load();
            const bool on = proc.apvts.getRawParameterValue("dadi_on")->load() > 0.5f;
            const auto glyph = labels::dadiGlyph();
            for (int i = 0; i < 16; ++i)
            {
                auto r = Rectangle<float>(i * (w + gap), 0, w, (float) getHeight() - 10.f);
                const int o = op(i);
                const bool locked = proc.dadiLocks[(size_t) i].load();
                auto path = roughRect(r, i * 13 + 5, 1.0f);
                if (o == 0) { g.setColour(ui::ink.withAlpha(0.35f)); g.strokePath(path, PathStrokeType(1.f)); }
                else { g.setColour(ui::ink); g.fillPath(path); }
                // ink level = which mutation (height of a little bar)
                g.setColour(o == 0 ? ui::ink.withAlpha(0.6f) : ui::cream);
                g.setFont(ui::display(20.f));
                g.drawText(glyph[o], r.withTrimmedBottom(18).toNearestInt(), Justification::centred);
                g.setFont(ui::text(8.5f));
                g.drawText(labels::dadiOps()[o].substring(0, 5).toLowerCase(), r.removeFromBottom(18.f).toNearestInt(), Justification::centred);
                if (locked) { g.setColour(ui::red); g.drawEllipse(r.withSizeKeepingCentre(w + 4, w + 4).translated(0, -20), 2.f); }
                if (on && i == playing) { g.setColour(ui::red); g.fillRect(r.getX(), (float) getHeight() - 6.f, w, 5.f); }
            }
        }
        StrataProcessor& proc;
        int cell = -1, start = 0; float acc = 0.f;
    };
    DadiCard(StrataProcessor& p) : Card(p, "DADI", "tutto", "dadi_on", 0.6f, 51), steps(p)
    {
        addAndMakeVisible(steps);
        auto* a = word(*this, rates, "1/16", 13.f, true); a->setTooltip("Uno step ogni sedicesimo."); a->onClick = [this] { setChoice("dadi_rate", 0); };
        auto* b = word(*this, rates, "1/8", 13.f, true); b->setTooltip("Uno step ogni ottavo (mutazioni più lunghe)."); b->onClick = [this] { setChoice("dadi_rate", 1); };
        dice.getProperties().set("icon", "star"); dice.getProperties().set("paper", true); dice.getProperties().set("style", "none");
        dice.setTooltip("Tira i dadi: nuove mutazioni sugli step non bloccati.");
        dice.onClick = [this] { proc.randomizeDadi(); steps.repaint(); };
        addAndMakeVisible(dice);
        chaos = std::make_unique<Knob>(p.apvts, "dadi_chaos", "caos", [](float v) { return String((int) v) + "%"; }, true,
                                       "Quanti step cambia il dado: 0% = nessuno, 100% = tutti.");
        addAndMakeVisible(*chaos);
    }
    void resized() override
    {
        auto b = body();
        steps.setBounds(b.removeFromTop(118));
        b.removeFromTop(8);
        rates[0]->setBounds(b.getX(), b.getY(), 50, 24);
        rates[1]->setBounds(b.getX() + 56, b.getY(), 44, 24);
        dice.setBounds(getWidth() - 74 - 70, 12, 50, 50);
        chaos->setBounds(b.getRight() - 150, b.getY() - 4, 150, 56);
        onBtn.setBounds(getWidth() - 74, 22, 50, 28);
    }
    void paintBody(Graphics& g) override
    {
        const int rate = (int) proc.apvts.getRawParameterValue("dadi_rate")->load();
        for (int i = 0; i < 2; ++i) rates[i]->setToggleState(i == rate, dontSendNotification);
        auto b = body(); b.removeFromTop(160);
        g.setColour(ui::ink.withAlpha(0.65f)); g.setFont(ui::text(11.5f));
        g.drawFittedText(String::fromUTF8("·  originale    M  specchio    ↓  ottava giù    A  alieno    F  freeze    R  reverse    S  stutter    K  scheletro"),
                         b.removeFromTop(32), Justification::topLeft, 2);
    }
    Steps steps;
    OwnedArray<TextButton> rates;
    TextButton dice;
    std::unique_ptr<Knob> chaos;
};

struct SuonaCard : public Card
{
    SuonaCard(StrataProcessor& p) : Card(p, "SUONA", "sidechain", "suona_on", 1.6f, 67)
    {
        mix = std::make_unique<Knob>(p.apvts, "suona_mix", "mix", [](float v) { return String((int) v) + "%"; }, true, "Quanto suono della traccia in sidechain.");
        hits = std::make_unique<Knob>(p.apvts, "suona_hits", "colpi", [](float v) { return String((int) v) + "%"; }, true, "Quanto attacco originale della batteria tenere sopra.");
        bands = std::make_unique<Knob>(p.apvts, "suona_bands", "bande", [](float v) { return labels::bandsN()[jlimit(0, 3, (int) std::round(v))]; }, true,
                                       "Precisione: più bande = la forma della batteria viene copiata più fedelmente.");
        for (auto* k : { mix.get(), hits.get(), bands.get() }) addAndMakeVisible(k);
    }
    void resized() override
    {
        auto b = body();
        int x = b.getRight() - 3 * 74;
        for (auto* k : { mix.get(), hits.get(), bands.get() }) { k->setBounds(x, b.getBottom() - 92, 74, 92); x += 74; }
        onBtn.setBounds(getWidth() - 74, 22, 50, 28);
    }
    void paintBody(Graphics& g) override
    {
        auto b = body();
        const bool con = proc.sidechainConnected.load();
        const float db = 20.f * std::log10(proc.sidechainLevel.load() + 1e-6f);
        g.setColour(ui::ink); g.setFont(ui::bold(14.f));
        g.drawText(con ? (db > -70.f ? "sidechain: arriva segnale" : "sidechain: silenzio") : "sidechain: non collegato", b.removeFromTop(20), Justification::centredLeft);
        auto bar = b.removeFromTop(16).toFloat();
        const float fill = con ? jlimit(0.f, 1.f, (db + 70.f) / 70.f) : 0.f;
        stipple(g, bar.withWidth(bar.getWidth() * fill), [](float fx, float) { return 0.3f + 0.7f * fx; }, ui::red, 5, 1.2f);
        g.setColour(ui::ink.withAlpha(0.3f)); g.strokePath(roughRect(bar, 3, 0.6f), PathStrokeType(1.f));
        b.removeFromTop(8);
        g.setColour(ui::ink.withAlpha(0.7f)); g.setFont(ui::text(11.5f));
        g.drawFittedText("La batteria suona un'altra traccia. In FL: \"Sidechain to this track\" dalla traccia sorgente, poi assegna l'ingresso sidechain di STRATA.",
                         b.removeFromTop(48).withTrimmedRight(4), Justification::topLeft, 3);
    }
    std::unique_ptr<Knob> mix, hits, bands;
};
} // namespace

// ================================================================== MATTER page
MatterPage::MatterPage(StrataProcessor& p) : proc(p)
{
    const char* idsL[3] = { ids::gT, ids::gN, ids::gX };
    const char* tips[3] = { "Tonale: note e armoniche. Giù del tutto = spento.", "Rumore: aria, fruscio, texture.", "Transienti: colpi e attacchi." };
    for (int i = 0; i < 3; ++i)
    {
        faders[i].setSliderStyle(Slider::LinearVertical);
        faders[i].setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        faders[i].setTooltip(tips[i]);
        addAndMakeVisible(faders[i]);
        faderAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, idsL[i], faders[i]);
        faders[i].setDoubleClickReturnValue(true, 0.0);
        faders[i].onValueChange = [this] { repaint(); };
    }
    dryBtn.setClickingTogglesState(true);
    dryBtn.getProperties().set("fs", 13.0);
    dryBtn.setTooltip("Acceso: i colpi saltano le fasce di TIME e restano secchi e a tempo.");
    addAndMakeVisible(dryBtn);
    dryAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::transDry, dryBtn);

    cards.add(new IntonaCard(p)); cards.add(new MirrorCard(p)); cards.add(new CascCard(p));
    cards.add(new DadiCard(p)); cards.add(new SuonaCard(p));
    for (auto* c : cards) addAndMakeVisible(c);
}

void MatterPage::resized()
{
    for (int i = 0; i < 3; ++i) faders[i].setBounds(36 + i * 92, 150, 80, 400);
    dryBtn.setBounds(36, 600, 260, 34);
    const Rectangle<int> rects[5] = { { 330, 4, 290, 322 }, { 612, 12, 290, 314 }, { 894, 2, 292, 326 }, { 336, 330, 560, 318 }, { 896, 334, 290, 314 } };
    for (int i = 0; i < 5; ++i)
    {
        cards[i]->setBounds(rects[i]);
        cards[i]->setTransform(AffineTransform::rotation(degreesToRadians(cards[i]->angle), (float) rects[i].getCentreX(), (float) rects[i].getCentreY()));
    }
}

void MatterPage::tick()
{
    // repaint the paper cards only when something they show has changed
    auto v = [this](const char* id) { return proc.apvts.getRawParameterValue(id)->load(); };
    int64 h = 0;
    for (auto id : { "intona_on", "intona_root", "intona_chord", "intona_str", "intona_oct", "mirror_on", "mirror_pivot", "mirror_mix",
                     "casc_on", "casc_ms", "casc_fb", "casc_mix", "casc_dir", "dadi_on", "dadi_rate", "dadi_chaos",
                     "suona_on", "suona_mix", "suona_hits", "suona_bands" })
        h = h * 31 + (int64) (v(id) * 10);
    for (int i = 0; i < 16; ++i) h = h * 31 + (int64) v(("dadi_s" + String(i + 1)).toRawUTF8()) + (proc.dadiLocks[(size_t) i].load() ? 7 : 0);
    if (h != lastHash) { lastHash = h; for (auto* c : cards) c->repaint(); }
    const int step = proc.dadiStep.load();
    if (step != lastStep && v("dadi_on") > 0.5f) { lastStep = step; cards[3]->repaint(); }
    const float lvl = 20.f * std::log10(proc.sidechainLevel.load() + 1e-6f);
    const bool con = proc.sidechainConnected.load();
    if (con != lastCon || std::abs(lvl - lastLvl) > 2.f) { lastCon = con; lastLvl = lvl; cards[4]->repaint(); }
}

void MatterPage::paint(Graphics& g)
{
    drawInk(g, "STRATI", ui::display(54.f), Rectangle<int>(30, 8, 270, 62), ui::cream, 0);
    g.setColour(ui::cream.withAlpha(0.65f)); g.setFont(ui::text(12.f));
    g.drawFittedText("il suono diviso in tre materie", Rectangle<int>(34, 68, 270, 18), Justification::topLeft, 1);
    const char* k[3] = { "T", "N", "X" };
    const char* nm[3] = { "tonale", "rumore", "transienti" };
    for (int i = 0; i < 3; ++i)
    {
        auto f = faders[i].getBounds();
        drawInk(g, k[i], ui::display(40.f), Rectangle<int>(f.getX(), 96, f.getWidth(), 44), ui::cream, 0, Justification::centred);
        g.setColour(ui::cream.withAlpha(0.6f)); g.setFont(ui::text(11.f));
        g.drawText(nm[i], f.getX() - 10, 136, f.getWidth() + 20, 14, Justification::centred);
        const float db = (float) faders[i].getValue();
        g.setColour(ui::cream); g.setFont(ui::bold(14.f));
        g.drawText(db <= -59.9f ? String::fromUTF8("−∞") : String(db, 1) + " dB", f.getX() - 10, 560, f.getWidth() + 20, 18, Justification::centred);
    }
}

// ================================================================== editor
StrataEditor::StrataEditor(StrataProcessor& p)
    : AudioProcessorEditor(&p), proc(p), timePage(p), matterPage(p)
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(content);
    content.setBounds(0, 0, 1200, 800);

    for (auto* t : { &timeTab, &matterTab }) { t->getProperties().set("style", "big"); t->getProperties().set("fs", 38.0); content.addAndMakeVisible(t); }
    timeTab.onClick = [this] { showPage(0); };
    matterTab.onClick = [this] { showPage(1); };
    timeTab.setTooltip("Le fasce di frequenza, ognuna con il suo tempo.");
    matterTab.setTooltip("Gli strati del suono e i moduli (intona, specchio, cascata, dadi, suona).");

    prevBtn.getProperties().set("style", "word"); nextBtn.getProperties().set("style", "word");
    prevBtn.getProperties().set("fs", 18.0); nextBtn.getProperties().set("fs", 18.0);
    prevBtn.onClick = [this] { stepPreset(-1); };
    nextBtn.onClick = [this] { stepPreset(1); };
    prevBtn.setTooltip("Preset precedente"); nextBtn.setTooltip("Preset successivo");
    diceBtn.getProperties().set("icon", "star"); diceBtn.getProperties().set("style", "none");
    diceBtn.setTooltip("Tira i dadi: nuove modalità e valori per le fasce non bloccate.");
    diceBtn.onClick = [this] { proc.randomizeBands(timePage.locks()); };
    for (auto* b : { &prevBtn, &nextBtn, &diceBtn }) content.addAndMakeVisible(b);

    const StringArray qn { "low lat", "bal", "hq" };
    const StringArray qt { "Latenza minima (circa 23 ms). Ideale per batteria.", "Via di mezzo: bassi più definiti.", "Massima qualità per suoni lunghi e bassi profondi (circa 93 ms)." };
    for (int i = 0; i < 3; ++i)
    {
        quality[i].setButtonText(qn[i]);
        quality[i].getProperties().set("style", "word"); quality[i].getProperties().set("fs", 13.0);
        quality[i].setTooltip(qt[i]);
        quality[i].onClick = [this, i] { if (auto* prm = proc.apvts.getParameter(ids::quality)) prm->setValueNotifyingHost(prm->convertTo0to1((float) i)); };
        content.addAndMakeVisible(quality[i]);
    }

    cycle = std::make_unique<DragValue>(proc.apvts, [] { return String(ids::cycle); }, [](int i) { return "ciclo " + labels::cycles()[i].toLowerCase(); });
    cycle->font = ui::bold(17.f);
    cycle->setTooltip(String::fromUTF8("Lunghezza del giro per la modalità velocità. Trascina su/giù."));
    content.addAndMakeVisible(*cycle);

    deltaBtn.setClickingTogglesState(true);
    deltaBtn.getProperties().set("style", "word"); deltaBtn.getProperties().set("fs", 15.0);
    deltaBtn.setTooltip("Ascolta solo la differenza che fa il plugin: così senti esattamente cosa cambia ogni controllo.");
    content.addAndMakeVisible(deltaBtn);
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, "delta", deltaBtn);

    mixKnob = std::make_unique<Knob>(proc.apvts, ids::mix, "dry / wet", [](float v) { return String((int) v) + "%"; }, false, "Quanto suono elaborato rispetto all'originale.");
    outKnob = std::make_unique<Knob>(proc.apvts, ids::out, "uscita", [](float v) { return (v > 0 ? "+" : "") + String(v, 1) + " dB"; }, false, "Volume finale.");
    content.addAndMakeVisible(*mixKnob); content.addAndMakeVisible(*outKnob);

    content.addAndMakeVisible(timePage);
    content.addChildComponent(matterPage);

    timeTab.setBounds(458, 6, 110, 52);
    matterTab.setBounds(574, 6, 150, 52);
    prevBtn.setBounds(740, 26, 26, 38);
    presetArea = { 768, 26, 250, 38 };
    nextBtn.setBounds(1020, 26, 26, 38);
    diceBtn.setBounds(1054, 14, 60, 60);
    for (int i = 0; i < 3; ++i) quality[i].setBounds(1122, 10 + i * 22, 70, 22);
    timePage.setBounds(0, 84, 1200, 656);
    matterPage.setBounds(0, 84, 1200, 656);
    cycle->setBounds(26, 748, 170, 44);
    deltaBtn.setBounds(214, 752, 130, 34);
    mixKnob->setBounds(900, 744, 140, 52);
    outKnob->setBounds(1048, 744, 140, 52);

    showPage(0);
    setResizable(true, true);
    setResizeLimits(600, 400, 1800, 1200);
    getConstrainer()->setFixedAspectRatio(1.5);
    setSize(1080, 720);
    startTimerHz(25);
}

StrataEditor::~StrataEditor() { stopTimer(); setLookAndFeel(nullptr); }

void StrataEditor::resized() { content.setTransform(AffineTransform::scale((float) getWidth() / 1200.f)); }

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
    proc.stepPreset(d);
    content.repaint();
}

void StrataEditor::savePresetDialog()
{
    auto* w = new AlertWindow("Salva preset", "Dai un nome al tuo preset:", MessageBoxIconType::NoIcon, &content);
    w->addTextEditor("name", proc.currentPresetName().fromFirstOccurrenceOf(String::fromUTF8("· "), false, false).toLowerCase());
    w->addButton("salva", 1, KeyPress(KeyPress::returnKey));
    w->addButton("annulla", 0, KeyPress(KeyPress::escapeKey));
    w->enterModalState(true, ModalCallbackFunction::create([this, w](int r)
    {
        if (r == 1)
        {
            const auto name = w->getTextEditorContents("name");
            if (! proc.saveUserPreset(name))
                AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "STRATA", "Non sono riuscito a salvare il preset.");
            content.repaint();
        }
    }), true);
}

void StrataEditor::presetMenu()
{
    PopupMenu menu, drums, melo, mine;
    for (int i = 0; i < proc.factoryCount(); ++i)
    {
        const auto cat = proc.factoryCategory(i);
        const auto name = proc.factoryName(i).fromFirstOccurrenceOf(String::fromUTF8("· "), false, false);
        if (cat == "DRUMS") drums.addItem(i + 1, name.toLowerCase());
        else if (cat == "MELODIE") melo.addItem(i + 1, name.toLowerCase());
        else menu.addItem(i + 1, proc.factoryName(i).toLowerCase());
    }
    menu.addSubMenu("batterie", drums);
    menu.addSubMenu("melodie / synth", melo);
    const auto user = proc.userPresets();
    for (int i = 0; i < user.size(); ++i) mine.addItem(1000 + i, user[i].getFileNameWithoutExtension());
    if (user.isEmpty()) mine.addItem(-1, "(ancora nessuno)", false);
    menu.addSeparator();
    menu.addSubMenu("i miei preset", mine);
    menu.addItem(900, String::fromUTF8("salva come mio preset…"));
    menu.addItem(901, "apri la cartella dei preset");
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&content).withTargetScreenArea(content.localAreaToGlobal(presetArea)),
                       [this, user](int r)
                       {
                           if (r <= 0) return;
                           if (r == 900) { savePresetDialog(); return; }
                           if (r == 901) { auto d = StrataProcessor::userPresetFolder(); d.createDirectory(); d.startAsProcess(); return; }
                           if (r >= 1000) proc.loadUserPreset(user[r - 1000]);
                           else proc.loadFactory(r - 1);
                           content.repaint();
                       });
}

void StrataEditor::timerCallback()
{
    const int q = (int) proc.apvts.getRawParameterValue(ids::quality)->load();
    for (int i = 0; i < 3; ++i) quality[i].setToggleState(i == q, dontSendNotification);
    if (page == 0) timePage.tick(); else matterPage.tick();
    // header / footer text: repaint only when it changes
    auto db = [this](const char* id) { return (int) (proc.apvts.getRawParameterValue(id)->load() * 10); };
    const String state = proc.currentPresetName() + "|" + String(proc.latencySamples.load()) + "|" + String((int) proc.hostBpm.load())
                       + "|" + String(db(ids::gT)) + String(db(ids::gN)) + String(db(ids::gX)) + String((int) proc.apvts.getRawParameterValue(ids::transDry)->load())
                       + "|" + String((int) proc.apvts.getRawParameterValue(ids::cycle)->load());
    if (state != lastHeader)
    {
        lastHeader = state;
        cycle->repaint();
        content.repaint(presetArea.expanded(4, 24));
        content.repaint(0, 744, 900, 56);
    }
}

void StrataEditor::Content::mouseUp(const MouseEvent& e)
{
    if (ed.presetArea.contains(e.getPosition())) ed.presetMenu();
}

void StrataEditor::Content::paint(Graphics& g)
{
    auto& p = ed.proc;
    g.setImageResamplingQuality(Graphics::lowResamplingQuality);
    g.setOpacity(1.f);
    g.drawImageAt(backgroundImage(), 0, 0);

    // logo: halftone-blurred poster type with chromatic ghosts, cropped by the edge
    const auto logoR = Rectangle<int>(-10, -26, 460, 132);
    drawInk(g, "STRATA", ui::display(128.f), logoR.translated(-5, 2), ui::red, 1, Justification::centredLeft, 0.55f);
    drawInk(g, "STRATA", ui::display(128.f), logoR.translated(5, -2), ui::blue, 1, Justification::centredLeft, 0.55f);
    drawInk(g, "STRATA", ui::display(128.f), logoR, ui::cream, 1, Justification::centredLeft, 1.f);

    // preset (hand-written label on a scrap of paper)
    auto pr = ed.presetArea.toFloat();
    auto scrap = roughRect(pr, 4, 1.6f);
    g.setColour(ui::cream); g.fillPath(scrap);
    tile(g, paperGrain(), pr.toNearestInt(), 1.f);
    g.setColour(ui::ink); g.setFont(ui::bold(14.f));
    const auto name = p.currentPresetName();
    g.drawText(name.toLowerCase(), pr.reduced(10.f, 0).toNearestInt(), Justification::centredLeft, true);
    g.setFont(ui::text(10.f)); g.setColour(ui::ink.withAlpha(0.55f));
    g.drawText(String::fromUTF8("▾"), pr.reduced(10.f, 0).toNearestInt(), Justification::centredRight);
    const double ms = p.latencySamples.load() / p.hostSampleRate.load() * 1000.0;
    g.setColour(ui::cream.withAlpha(0.6f)); g.setFont(ui::text(11.f));
    g.drawText(String(ms, 1) + " ms  ·  " + String(p.hostBpm.load(), 0) + " bpm", (int) pr.getX() + 4, (int) pr.getBottom() + 4, 240, 14, Justification::centredLeft);

    // footer notes
    const bool dry = p.apvts.getRawParameterValue(ids::transDry)->load() > 0.5f;
    auto db = [&](const char* id) { const float v = p.apvts.getRawParameterValue(id)->load(); return v <= -59.9f ? String::fromUTF8("−∞") : String(v, 1); };
    g.setColour(ui::cream.withAlpha(0.55f)); g.setFont(ui::text(12.f));
    g.drawText("strati   T " + db(ids::gT) + "   N " + db(ids::gN) + "   X " + db(ids::gX) + (dry ? "   transienti dry" : ""),
               372, 752, 500, 34, Justification::centredLeft);
}
