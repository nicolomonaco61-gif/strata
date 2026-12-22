#include "PluginEditor.h"
using namespace juce;
static const char* kZone[][2] { { "freq", "Frequenza" }, { "min", "Limite basso" }, { "max", "Limite alto" }, { "width", "Larghezza" }, { "wmin", "Larghezza minima" }, { "wmax", "Larghezza massima" } };
static const char* kTube[][3] { { "voltage", "Voltage", "Basso: scatti e crepitii. Alto: fuzz continuo." }, { "gain", "Gain", "Quanto suono entra nella scarica." }, { "crumble", "Decomposizione", "Quanto il suono si sbriciola in grani." }, { "feed", "Presa", "A zero brucia solo il suo range. Al massimo brucia tutto il suono e lo fa uscire nel suo range." }, { "blend", "Blend", "Equilibrio tra range pulito e distorto." }, { "contain", "Contieni", "Riporta gli armonici dentro il range." } };
static const char* kGlobal[][2] { { "input", "Ingresso" }, { "warmth", "Calore" }, { "low", "Bassi" }, { "high", "Alti" }, { "mix", "Mix" }, { "output", "Uscita" }, { "shift", "Sposta tutto" }, { "wscale", "Allarga tutto" }, { "amount", "Movimento" }, { "subFreq", "Frequenza sub" } };
BriciolaEditor::Page::Page() {
    Random r(3); grain = Image(Image::RGB, kW, kH, false); Image::BitmapData d(grain, Image::BitmapData::writeOnly); for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) { const float n = (r.nextFloat() - .5f) * .035f + (r.nextInt(900) == 0 ? -.12f : 0.f); d.setPixelColour(x, y, look::paper.withMultipliedBrightness(1 + n)); }
    name = look::melted("briciola", 54, 230, 64, 1.7f); setOpaque(true); }
void BriciolaEditor::Page::paint(Graphics& g) { g.drawImageAt(grain, 0, 0); g.setImageResamplingQuality(Graphics::highResamplingQuality); g.drawImage(name, Rectangle<float>(16, 4, 230, 64)); g.setColour(look::ink); g.setFont(look::font(19)); for (auto& h : heads) g.drawText(h.second, h.first, Justification::centredLeft); }
BriciolaEditor::BriciolaEditor(BriciolaProcessor& p) : AudioProcessorEditor(p), proc(p), graph(p), steps(p) {
    setLookAndFeel(&theme); addAndMakeVisible(page); auto add = [&](Component& c) { page.addAndMakeVisible(c); };
    add(graph); add(steps); graph.onSelect = [this](int i) { select(i); };
    for (auto& z : kZone) add(*zone.add(new Row(z[1]))); for (auto& z : kTube) { add(*tube.add(new Row(z[1]))); tube.getLast()->setTooltip(z[2]); } for (auto& z : kGlobal) { add(*global.add(new Row(z[1]))); global.getLast()->bind(proc.apvts, z[0]); }
    for (int i = 0; i < 5; ++i) { tabs[(size_t) i] = std::make_unique<Btn>(String(i + 1)); add(*tabs[(size_t) i]); tabs[(size_t) i]->onClick = [this, i] { select(i); }; }
    for (Component* c : std::initializer_list<Component*> { &on, &prev, &nextB, &preset, &movePreset, &tabPos, &tabSize, &less, &more, &reseed, &rate, &irr, &rnd, &smooth, &link, &sub, &repeat }) add(*c);
    on.onClick = [this] { auto* q = proc.apvts.getParameter(ids::p(point, "on")); q->beginChangeGesture(); q->setValueNotifyingHost(q->getValue() > .5f ? 0.f : 1.f); q->endChangeGesture(); refresh(); };
    prev.onClick = [this] { step(-1); }; nextB.onClick = [this] { step(1); }; preset.onClick = [this] { presetMenu(); }; movePreset.onClick = [this] { moveMenu(); }; tabPos.onClick = [this] { showKind(0); }; tabSize.onClick = [this] { showKind(1); }; less.onClick = [this] { steps.length(-1); }; more.onClick = [this] { steps.length(1); };
    add(count); count.setFont(look::font(15)); count.setColour(Label::textColourId, look::faded); repeat.setTitle("Sequenza casuale: variabile o ripetibile");
    less.setTooltip("Togli un passo"); more.setTooltip("Aggiungi un passo"); prev.setTitle("Preset precedente"); nextB.setTitle("Preset successivo");
    reseed.onClick = [this] { proc.set("seed", (float) (1 + Random::getSystemRandom().nextInt(9999))); }; sub.bind(proc.apvts, "subOn"); repeat.bind(proc.apvts, "repeat"); link.changed = rnd.changed = [this] { refresh(); };
    layout(); setResizable(true, true); getConstrainer()->setFixedAspectRatio((double) kW / kH); setResizeLimits(kW * 7 / 10, kH * 7 / 10, kW * 2, kH * 2); int first = 0; while (first < 4 && proc.value(ids::p(first, "on")) < .5f) ++first; select(proc.value(ids::p(first, "on")) > .5f ? first : 0); setSize(kW, kH); startTimerHz(10);
}
BriciolaEditor::~BriciolaEditor() { ask.reset(); setLookAndFeel(nullptr); }
void BriciolaEditor::resized() { page.setTransform(AffineTransform::scale((float) getWidth() / kW)); }
void BriciolaEditor::layout() {
    page.setBounds(0, 0, kW, kH); const int m = 20; prev.setBounds(400, 22, 30, 30); preset.setBounds(436, 22, 248, 30); nextB.setBounds(690, 22, 30, 30); movePreset.setBounds(kW - m - 190, 22, 190, 30);
    graph.setBounds(0, 72, kW, 376); const int top = 464, rowH = 38, y0 = top + 38; auto col = [&](OwnedArray<Row>& a, int from, int n, int x, int w) { for (int i = 0; i < n; ++i) a[from + i]->setBounds(x, y0 + i * rowH, w, 32); };
    page.heads.clear(); for (int i = 0; i < 5; ++i) tabs[(size_t) i]->setBounds(m + i * 31, top, 27, 27); 
    col(zone, 0, 6, m, 176); on.setBounds(220, top, 96, 27); col(tube, 0, 6, 220, 176);
    const int x = 420, w = 296; tabPos.setBounds(x, top, 94, 27); tabSize.setBounds(x + 100, top, 94, 27); rnd.setBounds(x, y0, 144, 27); smooth.setBounds(x + 152, y0, 144, 27); rate.setBounds(x, y0 + 38, 140, 32); irr.setBounds(x + 156, y0 + 38, 140, 32); steps.setBounds(x, y0 + 80, w, 104); less.setBounds(x, y0 + 194, 30, 27); more.setBounds(x + 36, y0 + 194, 30, 27); count.setBounds(x + 70, y0 + 194, 74, 27); link.setBounds(x + 146, y0 + 194, 150, 27);
    col(global, 0, 6, 740, 170); col(global, 6, 4, 930, 170); page.heads.push_back({ { 740, top, 200, 27 }, "Generale" }); sub.setBounds(930, y0 + 4 * rowH, 170, 27); reseed.setBounds(930, top, 170, 27); repeat.setBounds(930, y0 + 5 * rowH - 3, 170, 27); }
void BriciolaEditor::select(int i) { point = graph.selected = i; for (int k = 0; k < 6; ++k) { zone[k]->bind(proc.apvts, ids::p(i, kZone[k][0])); tube[k]->bind(proc.apvts, ids::p(i, kTube[k][0])); } showKind(kind); link.bind(proc.apvts, ids::p(i, "link")); refresh(); }
void BriciolaEditor::showKind(int k) { kind = k; const String a = k ? "size" : "pos"; auto id = [&](const char* s) { return ids::p(point, (a + s).toRawUTF8()); }; rnd.bind(proc.apvts, id("Rnd")); smooth.bind(proc.apvts, id("Smooth")); rate.bind(proc.apvts, id("Rate")); irr.bind(proc.apvts, id("Irr")); steps.show(point, k); refresh(); }
void BriciolaEditor::refresh() {
    const bool lit = proc.value(ids::p(point, "on")) > .5f, linked = proc.value(ids::p(point, "link")) > .5f, r = proc.motion(point, kind).random; for (int i = 0; i < 5; ++i) { tabs[(size_t) i]->setToggleState(i == point, dontSendNotification); tabs[(size_t) i]->setAlpha(i == point || proc.value(ids::p(i, "on")) > .5f ? 1.f : .4f); }
    on.setButtonText(lit ? "Acceso" : "Spento"); on.setToggleState(lit, dontSendNotification); tabPos.setToggleState(kind == 0, dontSendNotification); tabSize.setToggleState(kind == 1, dontSendNotification);
    const bool edit = kind == 0 || ! linked; for (Component* c : std::initializer_list<Component*> { &rnd, &smooth, &rate }) c->setEnabled(edit); irr.setEnabled(edit && r); steps.setEnabled(edit); steps.setAlpha(edit ? 1.f : .35f); less.setEnabled(edit && ! r); more.setEnabled(edit && ! r); less.setAlpha(less.isEnabled() ? 1.f : .35f); more.setAlpha(more.isEnabled() ? 1.f : .35f);
    const int n = proc.pattern(point, kind).n; count.setText(r ? String() : String(n) + (n == 1 ? " passo" : " passi"), dontSendNotification);
    preset.setButtonText(proc.presetName); }
void BriciolaEditor::timerCallback() { refresh(); }
void BriciolaEditor::step(int d) { const auto& s = presets::sounds(); int i = d > 0 ? -1 : 0; for (int k = 0; k < (int) s.size(); ++k) if (proc.presetName == s[(size_t) k].name) i = k; const int n = (int) s.size(); presets::apply(proc, s[(size_t) ((i + d + n) % n)]); select(0); }
void BriciolaEditor::presetMenu() {
    PopupMenu m; m.setLookAndFeel(&theme); PopupMenu groupMenu; String group; auto flush = [&] { if (group.isNotEmpty()) m.addSubMenu(group, groupMenu); groupMenu = {}; };
    for (auto& s : presets::sounds()) { if (group != s.group) { flush(); group = s.group; } groupMenu.addItem(s.name, true, proc.presetName == s.name, [this, &s] { presets::apply(proc, s); select(0); }); } flush();
    PopupMenu mine; for (auto& f : presets::folder(false).findChildFiles(File::findFiles, false, "*.briciola")) mine.addItem(f.getFileNameWithoutExtension(), [this, f] { if (! presets::load(proc, f, false)) AlertWindow::showMessageBoxAsync(MessageBoxIconType::NoIcon, "Preset non leggibile", "Il file " + f.getFileName() + look::u8(" è danneggiato."), {}, this); else select(point); });
    m.addSubMenu("I miei", mine, mine.getNumItems() > 0); m.addSeparator(); m.addItem("Salva preset", [this] { askSave(false); }); m.showMenuAsync(PopupMenu::Options().withTargetComponent(preset)); }
void BriciolaEditor::moveMenu() {
    PopupMenu m; m.setLookAndFeel(&theme); for (auto& v : presets::moves()) m.addItem(v.name, [this, &v] { presets::apply(proc, v); select(point); });
    PopupMenu mine; for (auto& f : presets::folder(true).findChildFiles(File::findFiles, false, "*.briciola")) mine.addItem(f.getFileNameWithoutExtension(), [this, f] { if (presets::load(proc, f, true)) select(point); }); m.addSeparator(); m.addSubMenu("I miei", mine, mine.getNumItems() > 0); m.addItem("Salva movimento", [this] { askSave(true); }); m.showMenuAsync(PopupMenu::Options().withTargetComponent(movePreset)); }
void BriciolaEditor::askSave(bool movement) {
    ask = std::make_unique<AlertWindow>(movement ? "Salva movimento" : "Salva preset", "", MessageBoxIconType::NoIcon, this); ask->setLookAndFeel(&theme); ask->addTextEditor("n", movement ? String() : proc.presetName, "Nome"); ask->addButton("Salva", 1, KeyPress(KeyPress::returnKey)); ask->addButton("Annulla", 0, KeyPress(KeyPress::escapeKey));
    ask->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<BriciolaEditor>(this), movement](int r) { if (! safe) return; const auto n = safe->ask->getTextEditorContents("n"); safe->ask->setVisible(false); if (r == 1 && ! presets::save(safe->proc, n, movement)) AlertWindow::showMessageBoxAsync(MessageBoxIconType::NoIcon, "Non salvato", "Scrivi un nome per il preset e riprova.", {}, safe); }), false); }
