#include "PluginEditor.h"

namespace pt
{
const juce::Colour kAccents[6] = { juce::Colour (0xff6fb8b0), juce::Colour (0xffd4a24c), juce::Colour (0xff7f9fd6),
                                   juce::Colour (0xffa493d1), juce::Colour (0xffd98c7a), juce::Colour (0xff9bbd7f) };
const char* kAccentNames[6] = { "Teal", "Amber", "Blue", "Lavender", "Coral", "Sage" };
juce::Colour Theme::accent = kAccents[0];

static const juce::Colour cText (0xffd9dce1), cDim (0xff7c828c), cPanel (0xff1b1e23);
static juce::Font F (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

static void fillMeterGradient (juce::Graphics& g, juce::Rectangle<float> r, float alpha)
{
    juce::ColourGradient cg (juce::Colour (0xff3fbf7f), r.getX(), r.getBottom(), juce::Colour (0xffe5534b), r.getX(), r.getY(), false);
    cg.addColour (0.5, juce::Colour (0xff3fbf7f)); cg.addColour (0.78, juce::Colour (0xffe3b341));
    g.setGradientFill (cg); g.setOpacity (alpha); g.fillRect (r);
}

void LevelBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    juce::Path clip; clip.addRoundedRectangle (b, b.getWidth() * 0.5f);
    g.saveState(); g.reduceClipRegion (clip);
    fillMeterGradient (g, b, 0.20f);
    const float h = b.getHeight() * level;
    if (h > 0.5f)
    {
        g.saveState(); g.reduceClipRegion (b.withTop (b.getBottom() - h).toNearestInt());
        fillMeterGradient (g, b, 0.82f);
        g.restoreState();
    }
    g.restoreState();
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (b.reduced (0.5f), b.getWidth() * 0.5f, 1.f);
    if (hold > 0.003f)
    {
        const float y = b.getBottom() - b.getHeight() * hold;
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRoundedRectangle (b.getX(), juce::jmax (b.getY(), y - 1.f), b.getWidth(), 2.f, 1.f);
    }
}

void TabStrip::paint (juce::Graphics& g)
{
    const float y = (float) getHeight() - 1.f;
    g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (0.f, y, (float) getWidth(), 1.f);
    g.setFont (F (13.f, true));
    for (int i = 0; i < labels.size(); ++i)
    {
        const bool on = i == index;
        g.setColour (on ? Theme::accent : (i == hover ? juce::Colour (0xffd9dce1) : cDim));
        g.drawText (labels[i], i * cw, 0, cw, getHeight() - 2, juce::Justification::centred, false);
    }
    g.setColour (Theme::accent);
    g.fillRoundedRectangle (pos * (float) cw + 4.f, y - 1.f, (float) cw - 8.f, 2.f, 1.f);
}

void DriveLed::paint (juce::Graphics& g)
{
    // vert -> orange (0.78) -> rouge (1.0), en continu
    const juce::Colour green (0xff3fbf7f), orange (0xffe3b341), red (0xffe5534b);
    const juce::Colour c = level < 0.5f ? green
                         : level < 0.78f ? green.interpolatedWith (orange, (level - 0.5f) / 0.28f)
                                         : orange.interpolatedWith (red, (level - 0.78f) / 0.22f);
    const auto ctr = getLocalBounds().toFloat().getCentre();
    juce::ColourGradient glow (c.withAlpha (0.35f), ctr.x, ctr.y, c.withAlpha (0.f), ctr.x + 10.f, ctr.y, true);
    g.setGradientFill (glow); g.fillEllipse (ctr.x - 10.f, ctr.y - 10.f, 20.f, 20.f);
    g.setColour (c); g.fillEllipse (ctr.x - 5.f, ctr.y - 5.f, 10.f, 10.f);
    g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawEllipse (ctr.x - 5.f, ctr.y - 5.f, 10.f, 10.f, 1.f);
}

void GhostButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    if (segment) { g.setColour (juce::Colours::white.withAlpha (toggled ? 0.11f : 0.045f)); g.fillRoundedRectangle (b, 4.f); }
    else if (over) { g.setColour (juce::Colours::white.withAlpha (isMouseButtonDown() ? 0.10f : 0.06f)); g.fillRoundedRectangle (b, 4.f); }
    const auto col = toggled ? Theme::accent : (segment ? cDim : baseColour);
    if (power)
    {
        g.setColour (toggled ? Theme::accent : cDim);
        juce::Path pw; const auto c = b.getCentre();
        pw.addCentredArc (c.x, c.y + 0.5f, 6.f, 6.f, 0.f, juce::degreesToRadians (35.f), juce::degreesToRadians (325.f), true);
        pw.startNewSubPath (c.x, c.y - 8.f); pw.lineTo (c.x, c.y - 1.f);
        g.strokePath (pw, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    auto f = F (fontSize, bold);
    juce::String d = dim.isEmpty() ? juce::String() : dim + "  ";
    const float wd = d.isEmpty() ? 0.f : juce::GlyphArrangement::getStringWidth (f, d);
    const float wt = juce::GlyphArrangement::getStringWidth (f, text);
    float x = (showCaret || left) ? b.getX() + leftPad : (b.getWidth() - wd - wt) * 0.5f;
    g.setFont (f);
    if (! d.isEmpty()) { g.setColour (cDim); g.drawText (d, juce::Rectangle<float> (x, 0, wd + 2, b.getHeight()), juce::Justification::centredLeft, false); }
    g.setColour (col); g.drawText (text, juce::Rectangle<float> (x + wd, 0, wt + 4, b.getHeight()), juce::Justification::centredLeft, false);
    if (showCaret) { g.setColour (cDim); g.setFont (F (11.f)); g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe"), getLocalBounds().withTrimmedRight (10), juce::Justification::centredRight, false); }
}

void Panel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.f);
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (b.translated (0, 6).expanded (2), 10.f);
    g.setColour (cPanel.withAlpha (0.97f)); g.fillRoundedRectangle (b, 8.f);
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawRoundedRectangle (b, 8.f, 1.f);
}


// Filet en comete : opaque et epais a la pointe, s'amincit et s'estompe vers l'origine (120 deg max).
// Rendu en une seule image ARGB a la resolution physique : pas de segments, donc pas de points aux jointures.
static void drawComet (juce::Graphics& g, float cx, float cy, float r, float u, float a0, float a1)
{
    const float span = std::abs (a1 - a0);
    if (span < 0.01f) return;
    const float dir = a1 >= a0 ? 1.f : -1.f, L = juce::jmin (span, juce::degreesToRadians (120.f));
    const float s = juce::jmax (1.f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    const float half = r + 3.f * u;
    const int W = (int) std::ceil (2.f * half * s);
    juce::Image img (juce::Image::ARGB, W, W, true);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const auto col = Theme::accent;
        const float tipx = r * std::sin (a1), tipy = -r * std::cos (a1), hw0 = 1.7f * u;
        for (int py = 0; py < W; ++py)
        {
            auto* row = (juce::PixelARGB*) bd.getLinePointer (py);
            const float dy = ((float) py + 0.5f) / s - half;
            for (int px = 0; px < W; ++px)
            {
                const float dx = ((float) px + 0.5f) / s - half;
                const float rr = std::sqrt (dx * dx + dy * dy);
                if (std::abs (rr - r) > 2.2f * u) continue;
                const float th = std::atan2 (dx, -dy);
                const float f = (a1 - th) * dir / L;
                float cov, op;
                if (f >= 0.f && f <= 1.f)
                {
                    const float hw = (3.4f - 2.4f * f) * 0.5f * u;
                    cov = juce::jlimit (0.f, 1.f, (hw - std::abs (rr - r)) * s + 0.5f);
                    op = std::pow (1.f - f, 1.6f) * 0.95f + 0.03f;
                }
                else if (f < 0.f)   // bout arrondi a la pointe
                {
                    const float d = std::hypot (dx - tipx, dy - tipy);
                    cov = juce::jlimit (0.f, 1.f, (hw0 - d) * s + 0.5f); op = 0.98f;
                }
                else continue;
                if (cov <= 0.f) continue;
                juce::PixelARGB p (juce::uint8 (juce::jlimit (0.f, 255.f, 255.f * cov * op)), col.getRed(), col.getGreen(), col.getBlue());
                p.premultiply();
                row[px] = p;
            }
        }
    }
    g.setOpacity (1.f);   // drawImage applique l opacite courante
    g.drawImage (img, juce::Rectangle<float> (cx - half, cy - half, 2.f * half, 2.f * half), juce::RectanglePlacement::stretchToFit);
}

// LookAndFeel : potards plats, arc d'accent fin depuis l'origine, curseurs fins
struct LNF : juce::LookAndFeel_V4
{
    LNF()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfd1b1e23));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffd9dce1));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::white.withAlpha (0.08f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xffd9dce1));
        setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xff7c828c));
    }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (13.f)); }
    int getPopupMenuBorderSize() override { return 6; }
    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        auto b = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (1.f);
        g.setColour (juce::Colour (0xff1b1e23)); g.fillRoundedRectangle (b, 8.f);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (b, 8.f, 1.f);
    }
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSep, int, int& w, int& h) override
    {
        if (isSep) { w = 10; h = 9; return; }
        w = (int) juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text) + 36; h = 28;
    }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSep, bool isActive, bool isHighlighted, bool isTicked,
                            bool, const juce::String& text, const juce::String&, const juce::Drawable*, const juce::Colour*) override
    {
        if (isSep) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY())); return; }
        auto r = area.toFloat().reduced (1.f, 0.f);
        if (isHighlighted && isActive) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, 4.f); }
        g.setColour (isTicked ? Theme::accent : juce::Colour (0xffd9dce1).withAlpha (isActive ? 1.f : 0.4f));
        g.setFont (getPopupMenuFont());
        g.drawText (text, area.withTrimmedLeft (10).withTrimmedRight (10), juce::Justification::centredLeft, false);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
    {
        const float size = (float) juce::jmin (w, h);
        auto b = juce::Rectangle<float> (x + (w - size) * 0.5f, y + (h - size) * 0.5f, size, size);
        const float u = size / 120.f;
        const auto* k = dynamic_cast<Knob*> (&s);
        const double o = k ? s.valueToProportionOfLength (k->origin) : 0.0;
        const float a0 = juce::degreesToRadians (-135.f + (float) o * 270.f), a1 = juce::degreesToRadians (-135.f + pos * 270.f);
        const float cx = b.getCentreX(), cy = b.getCentreY(), r = 50.f * u;
        // anneau discret
        { juce::Path tr; tr.addCentredArc (cx, cy, r, r, 0.f, juce::degreesToRadians (-135.f), juce::degreesToRadians (135.f), true);
          g.setColour (juce::Colours::white.withAlpha (0.07f));
          g.strokePath (tr, juce::PathStrokeType (1.5f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        // aiguille de valeur, a l'interieur de l'anneau : suit la valeur courante
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawLine (cx + 37.f * u * std::sin (a1), cy - 37.f * u * std::cos (a1), cx + 44.f * u * std::sin (a1), cy - 44.f * u * std::cos (a1), 1.4f * u);
        // filet en traine : un seul trace continu (rendu pixel par pixel, sans jointures)
        drawComet (g, cx, cy, r, u, a0, a1);
    }
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = y + h * 0.5f;
        g.setColour (juce::Colours::white.withAlpha (0.14f)); g.fillRoundedRectangle ((float) x, cy - 1.f, (float) w, 2.f, 1.f);
        g.setColour (Theme::accent); g.fillRoundedRectangle ((float) x, cy - 1.f, pos - x, 2.f, 1.f);
        g.setColour (juce::Colour (0xffd9dce1)); g.fillEllipse (pos - 5.f, cy - 5.f, 10.f, 10.f);
    }
    void drawCornerResizer (juce::Graphics& g, int w, int h, bool, bool) override
    {
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawLine ((float) w - 4, (float) h - 12, (float) w - 12, (float) h - 4, 1.4f);
        g.drawLine ((float) w - 4, (float) h - 8, (float) w - 8, (float) h - 4, 1.4f);
    }
};
}

using namespace pt;

struct AboutPanel : public Panel
{
    std::function<void (int)> onPick;
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (Theme::accent);
        juce::Path a; a.addCentredArc (28.f + 20.f, 46.f, 20.f, 20.f, 0, 0, juce::degreesToRadians (315.f), true);
        g.strokePath (a, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle (48.f - 6.f, 36.f, 12.f, 2.4f, 1.2f);
        g.fillRect (48.f - 7.f, 45.f, 14.f, 2.2f);
        juce::Path k; k.startNewSubPath (48.f - 6.f, 55.f); k.cubicTo (48.f - 3.f, 51.f, 48.f + 3.f, 51.f, 48.f + 6.f, 55.f);
        g.strokePath (k, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setFont (juce::Font (juce::FontOptions (22.f, juce::Font::bold))); g.setColour (juce::Colour (0xffd9dce1));
        g.drawText ("Pre-T", 84, 26, 220, 28, juce::Justification::centredLeft, false);
        g.setFont (juce::Font (juce::FontOptions (12.f))); g.setColour (juce::Colour (0xff7c828c));
        g.drawText ("Dual tube preamp", 84, 54, 220, 16, juce::Justification::centredLeft, false);
        auto row = [&] (const char* k2, const juce::String& v, int y) {
            g.setColour (juce::Colour (0xff7c828c)); g.setFont (juce::Font (juce::FontOptions (13.f))); g.drawText (k2, 20, y, 90, 18, juce::Justification::centredLeft, false);
            g.setColour (juce::Colour (0xffd9dce1)); g.drawText (v, 110, y, 210, 18, juce::Justification::centredLeft, false); };
        row ("Version", JucePlugin_VersionString, 92); row ("Developer", juce::String::fromUTF8 ("Ga\xc3\xabtan Bonnard"), 118);
        row ("Formats", "VST3, AU", 144);
        g.setColour (juce::Colour (0xff7c828c)); g.setFont (juce::Font (juce::FontOptions (11.f)));
        g.drawText ("ACCENT", 20, 186, 100, 14, juce::Justification::centredLeft, false);
        g.drawText ("WINDOW SIZE", 20, 238, 120, 14, juce::Justification::centredLeft, false);
        for (int i = 0; i < 6; ++i)
        {
            const auto r = juce::Rectangle<float> (20.f + 36.f * i, 204.f, 30.f, 30.f).reduced (2.f);
            g.setColour (kAccents[i]); g.fillEllipse (r.reduced (3.f));
            if (kAccents[i] == Theme::accent) g.drawEllipse (r, 2.f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 6; ++i) if (juce::Rectangle<int> (20 + 36 * i, 204, 30, 30).contains (e.getPosition()) && onPick) onPick (i);
    }
};

//==============================================================================
struct PreTAudioProcessorEditor::Root : public juce::Component
{
    PreTAudioProcessorEditor& ed; PreTAudioProcessor& p; LNF lnf;
    int curCh = 0;
    TabStrip inTabs { { "MIC", "LINE" }, 58 }, hpfTabs { { "OFF", "80 Hz", "160 Hz" }, 56 };
    GhostButton linkB, about, prevB, presetB, nextB, abA, abCopy, abB, byp, modeB, autoB, osB, qB, chB, phaseB, modelB, tr1B, tr2B, advB;
    Knob drive, gain, out;
    LevelBar inM { false }, outM { false }; DriveLed driveBar;
    GhostButton inPk, outPk;
    juce::Label latency;
    std::unique_ptr<juce::SliderParameterAttachment> aDrive, aGain, aOut;
    // panneaux
    Panel presetP, advP; AboutPanel aboutP; int boundCh = 0;
    juce::TextEditor search;
    std::vector<std::unique_ptr<GhostButton>> presetRows, sizeB; std::vector<std::unique_ptr<juce::Label>> presetHdr;
    GhostButton psave, psaveAs, prename, pdelete;
    juce::Label advTitle; juce::Slider advS[4]; juce::Label advL[4], advV[4];
    std::unique_ptr<juce::SliderParameterAttachment> advA[4];
    float inLv = 0, outLv = 0, drLv = 0;
    juce::StringArray factoryNames;

    juce::AudioParameterChoice* ch (const char* id) { return dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id)); }
    juce::AudioParameterBool* bl (const char* id) { return dynamic_cast<juce::AudioParameterBool*> (p.apvts.getParameter (id)); }
    juce::String cid (const char* base) { return juce::String (base) + juce::String (activeCh()); }
    int activeCh() { return ((int) p.apvts.getRawParameterValue ("mode")->load() == 0) ? 0 : curCh; }
    void setChoice (const juce::String& id, int v) { if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id))) { c->beginChangeGesture(); *c = v; c->endChangeGesture(); } }
    int getChoice (const juce::String& id) { return (int) p.apvts.getRawParameterValue (id)->load(); }
    void cycle (const juce::String& id, int n) { setChoice (id, (getChoice (id) + 1) % n); }
    void setBool (const juce::String& id, bool v) { if (auto* c = dynamic_cast<juce::AudioParameterBool*> (p.apvts.getParameter (id))) { c->beginChangeGesture(); *c = v; c->endChangeGesture(); } }
    bool getBool (const juce::String& id) { return p.apvts.getRawParameterValue (id)->load() > 0.5f; }

    void menu (GhostButton& b, const juce::String& id, const juce::StringArray& names, std::function<void()> after = {})
    {
        juce::PopupMenu m; m.setLookAndFeel (&lnf); const int cur = getChoice (id);
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&b).withMinimumWidth (b.getWidth()).withStandardItemHeight (28),
                         [this, id, after] (int r) { if (r > 0) { setChoice (id, r - 1); if (after) after(); } });
    }
    template <class B> void setup (B& b, const juce::String& t, std::function<void()> f, float fs = 13.f, bool bold = false)
    { b.text = t; b.onClick = std::move (f); b.fontSize = fs; b.bold = bold; addAndMakeVisible (b); }

    Root (PreTAudioProcessorEditor& e) : ed (e), p (e.proc)
    {
        setSize (1000, 520);
        Theme::accent = kAccents[juce::jlimit (0, 5, p.accentIndex)];
        setLookAndFeel (&lnf);
        for (auto& f : PreTAudioProcessor::factoryPresets()) factoryNames.add (f.name);

        setup (about, "Pre-T", [this] { togglePanel (&aboutP); }, 14.f, true); about.baseColour = juce::Colour (0xff9aa0aa); about.left = true; about.leftPad = 50.f;
        setup (prevB, juce::String::fromUTF8 ("\xe2\x97\x82"), [this] { stepPreset (-1); }, 12.f); prevB.baseColour = cDim;
        setup (nextB, juce::String::fromUTF8 ("\xe2\x96\xb8"), [this] { stepPreset (1); }, 12.f); nextB.baseColour = cDim;
        setup (presetB, "Init", [this] { togglePanel (&presetP); }); presetB.showCaret = true;
        setup (abA, "A", [this] { p.selectAB (0); }, 13.f, true); abA.isToggle = true;
        setup (abB, "B", [this] { p.selectAB (1); }, 13.f, true); abB.isToggle = true;
        setup (abCopy, juce::String::fromUTF8 ("\xe2\x96\xb8"), [this] { p.copyAB(); }, 12.f); abCopy.baseColour = cDim;
        setup (byp, "", [this] { setBool ("bypass", ! getBool ("bypass")); }); byp.isToggle = true; byp.power = true;
        setup (modeB, "", [this] { menu (modeB, "mode", { "Stereo", "L/R", "M/S" }); }); modeB.dim = "Mode";
        setup (autoB, "Auto gain", [this] { setBool ("auto", ! getBool ("auto")); }, 13.f, true);
        setup (osB, "", [this] { menu (osB, "os", { "1x", "2x", "4x" }); }); osB.dim = "OS";
        setup (qB, "", [this] { menu (qB, "quality", { "Max", "Normal", "Eco" }); }); qB.dim = "Quality";
        setup (linkB, "Link", [this] { setBool ("link", ! getBool ("link")); }, 13.f, true);
        setup (chB, "", [this] { curCh = 1 - curCh; rebind(); }, 15.f);
        inTabs.onSelect = [this] (int i) { setChoice (cid ("inp"), i); }; addAndMakeVisible (inTabs);
        setup (phaseB, juce::String::fromUTF8 ("\xc3\x98"), [this] { setBool ("phase", ! getBool ("phase")); }, 15.f);
        hpfTabs.onSelect = [this] (int i) { setChoice (cid ("hpf"), i); }; addAndMakeVisible (hpfTabs);
        setup (modelB, "", [this] { menu (modelB, "model", { "Neutral", "Faithful", "Classic" }); });
        setup (tr1B, "", [this] { menu (tr1B, "tr1", { "OEP A262A3E", "Lundahl LL1528" }); });
        setup (tr2B, "", [this] { menu (tr2B, "tr2", { "OEP A262A2E", "Lundahl LL5402" }); });
        setup (advB, "Advanced", [this] { togglePanel (&advP); }, 13.f, true); advB.showCaret = false;
        latency.setFont (F (11.f)); latency.setColour (juce::Label::textColourId, juce::Colour (0xff5d636d)); latency.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (latency);
        for (auto* k : { &drive, &gain, &out }) addAndMakeVisible (k);
        drive.origin = 0.0; gain.origin = 1.0; out.origin = 0.0;
        for (auto* b : { &inPk, &outPk }) { b->fontSize = 11.f; b->baseColour = cDim; b->onClick = [this] { p.resetHolds(); }; addAndMakeVisible (*b); }
        addAndMakeVisible (inM); addAndMakeVisible (outM); addAndMakeVisible (driveBar);
        rebind();
        buildPanels();
        addChildComponent (presetP); addChildComponent (aboutP); addChildComponent (advP);
    }
    ~Root() override { setLookAndFeel (nullptr); for (auto& sl : advS) sl.setLookAndFeel (nullptr); }

    void rebind()
    {
        boundCh = activeCh();
        aDrive.reset(); aGain.reset(); aOut.reset();
        aDrive = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (cid ("drive")), drive);
        aGain = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (cid ("gain")), gain);
        aOut = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (cid ("out")), out);
        drive.setDoubleClickReturnValue (true, 0.0); gain.setDoubleClickReturnValue (true, 7.0); out.setDoubleClickReturnValue (true, 5.0);
        out.origin = 0.0; gain.origin = 1.0; drive.origin = 0.0;
    }

    void togglePanel (juce::Component* c)
    {
        const bool was = c->isVisible();
        presetP.setVisible (false); aboutP.setVisible (false); advP.setVisible (false);
        if (! was) { if (c == &presetP) refreshPresetRows(); c->setVisible (true); c->toFront (false); }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (juce::Component* pn : std::initializer_list<juce::Component*> { &presetP, &aboutP, &advP }) if (pn->isVisible() && ! pn->getBounds().contains (e.getPosition())) pn->setVisible (false);
    }

    //---------------- presets
    void stepPreset (int d)
    {
        auto user = p.getUserPresetNames();
        juce::StringArray all = factoryNames; all.addArray (user);
        int i = all.indexOf (p.currentPresetName); i = (i < 0 ? 0 : i + d + all.size()) % all.size();
        loadByName (all[i]);
    }
    void loadByName (const juce::String& n)
    {
        const int fi = factoryNames.indexOf (n);
        if (fi >= 0) p.loadFactoryPreset (fi); else p.loadUserPreset (n);
    }
    void refreshPresetRows()
    {
        presetRows.clear(); presetHdr.clear();
        const auto q = search.getText().trim();
        int y = 52; auto header = [&] (const char* t) {
            auto l = std::make_unique<juce::Label>(); l->setText (t, juce::dontSendNotification); l->setFont (F (11.f)); l->setColour (juce::Label::textColourId, cDim);
            l->setBounds (18, y + 4, 200, 16); y += 22; presetP.addAndMakeVisible (*l); presetHdr.push_back (std::move (l)); };
        auto add = [&] (const juce::String& n) {
            if (q.isNotEmpty() && ! n.containsIgnoreCase (q)) return;
            auto b = std::make_unique<GhostButton>(); b->text = n; b->fontSize = 13.f; b->left = true;
            b->toggled = (n == p.currentPresetName);
            b->onClick = [this, n] { loadByName (n); presetP.setVisible (false); };
            b->setBounds (8, y, 324, 28); y += 28; presetP.addAndMakeVisible (*b); presetRows.push_back (std::move (b));
        };
        header ("FACTORY");
        for (auto& n : factoryNames) add (n);
        auto users = p.getUserPresetNames();
        if (users.size() > 0) { header ("USER"); for (auto& n : users) add (n); }
        presetP.repaint();
    }
    void promptName (const juce::String& title, const juce::String& init, std::function<void (juce::String)> cb)
    {
        auto* w = new juce::AlertWindow (title, "", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("n", init); w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, cb] (int r) { if (r == 1) { auto t = w->getTextEditorContents ("n").trim(); if (t.isNotEmpty()) cb (t); } }), true);
    }

    void buildPanels()
    {
        // presets
        presetP.setBounds (176, 56, 340, 360);
        search.setTextToShowWhenEmpty ("Search presets", cDim); search.setBounds (16, 12, 308, 32);
        search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white.withAlpha (0.05f));
        search.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        search.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        search.setColour (juce::TextEditor::textColourId, cText); search.setFont (F (13.f));
        search.onTextChange = [this] { refreshPresetRows(); };
        presetP.addAndMakeVisible (search);
        auto sm = [this] (GhostButton& b, const juce::String& t, int x, int w, std::function<void()> f) { b.text = t; b.fontSize = 12.f; b.baseColour = juce::Colour (0xff9aa0aa); b.onClick = std::move (f); b.setBounds (x, 320, w, 30); presetP.addAndMakeVisible (b); };
        sm (psave, "Save", 12, 56, [this] { if (factoryNames.indexOf (p.currentPresetName) < 0) p.saveUserPreset (p.currentPresetName); else saveAs(); });
        sm (psaveAs, juce::String::fromUTF8 ("Save as\xe2\x80\xa6"), 72, 84, [this] { saveAs(); });
        sm (prename, "Rename", 160, 70, [this] { if (factoryNames.indexOf (p.currentPresetName) >= 0) return; auto old = p.currentPresetName;
            promptName ("Rename preset", old, [this, old] (juce::String n) { p.saveUserPreset (n); p.deleteUserPreset (old); refreshPresetRows(); }); });
        sm (pdelete, "Delete", 234, 62, [this] { if (factoryNames.indexOf (p.currentPresetName) >= 0) return; p.deleteUserPreset (p.currentPresetName); p.currentPresetName = "Init"; refreshPresetRows(); });
        // advanced
        advP.setBounds (416, 520 - 58 - 150, 560, 150);
        const char* lab[4] = { "Input transformer inductance", "Output transformer inductance", "Source impedance", "Load impedance" };
        const char* ids[4] = { "l1", "l2", "zs", "zl" };
        for (int i = 0; i < 4; ++i)
        {
            const int cx = 20 + (i % 2) * 272, cy = 40 + (i / 2) * 48;
            advL[i].setText (lab[i], juce::dontSendNotification); advL[i].setFont (F (12.f)); advL[i].setColour (juce::Label::textColourId, cDim); advL[i].setBounds (cx, cy, 190, 16);
            advV[i].setFont (F (12.f, true)); advV[i].setColour (juce::Label::textColourId, cText); advV[i].setJustificationType (juce::Justification::centredRight); advV[i].setBounds (cx + 190, cy, 60, 16);
            advS[i].setSliderStyle (juce::Slider::LinearHorizontal); advS[i].setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            advS[i].setLookAndFeel (&lnf); advS[i].setBounds (cx, cy + 18, 250, 18);
            advA[i] = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (ids[i]), advS[i]);
            advS[i].onValueChange = [this, i] { advV[i].setText (advText (i), juce::dontSendNotification); };
            advV[i].setText (advText (i), juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &advL[i], &advV[i], &advS[i] }) advP.addAndMakeVisible (c);
        }
        advTitle.setText ("ADVANCED", juce::dontSendNotification); advTitle.setFont (F (11.f)); advTitle.setColour (juce::Label::textColourId, cDim); advTitle.setBounds (20, 12, 200, 16); advP.addAndMakeVisible (advTitle);
        // about
        aboutP.setBounds (24, 56, 340, 300);
        aboutP.onPick = [this] (int i) { Theme::accent = kAccents[i]; p.accentIndex = i; p.saveGlobalSettings(); repaint(); aboutP.repaint(); };
        const int pct[5] = { 75, 100, 125, 150, 200 };
        int zx = 20;
        for (int i = 0; i < 5; ++i)
        {
            auto b = std::make_unique<GhostButton>(); b->text = juce::String (pct[i]) + "%"; b->fontSize = 12.f; b->setBounds (zx, 258, 56, 28); zx += 60;
            b->onClick = [this, i, pct] { const int w = (int) std::lround (1000 * pct[i] / 100.0), h = (int) std::lround (520 * pct[i] / 100.0); ed.setSize (w, h); };
            aboutP.addAndMakeVisible (*b); sizeB.push_back (std::move (b));
        }
    }
    juce::String advText (int i)
    {
        const double v = advS[i].getValue();
        switch (i) { case 0: case 1: return juce::String::fromUTF8 ("\xc3\x97") + juce::String (v, 2);
                     case 2: case 3: return v >= 1000 ? juce::String (v / 1000.0, 1) + juce::String::fromUTF8 (" k\xce\xa9") : juce::String ((int) v) + juce::String::fromUTF8 (" \xce\xa9");
                     default: return juce::String (v, 1); }
    }
    void saveAs() { promptName (juce::String::fromUTF8 ("Save preset as\xe2\x80\xa6"), "", [this] (juce::String n) { p.saveUserPreset (n); refreshPresetRows(); }); }

    //---------------- dessin
    static void drawTriode (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float s = r.getWidth() / 120.f, w = 5.f * s;
        auto P = [&] (float x, float y) { return juce::Point<float> (r.getX() + x * s, r.getY() + y * s); };
        const juce::PathStrokeType st (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (Theme::accent);
        juce::Path a; a.addCentredArc (P (60, 60).x, P (60, 60).y, 44.f * s, 44.f * s, 0, 0, juce::degreesToRadians (315.f), true);
        g.strokePath (a, st);
        juce::Path pl; pl.startNewSubPath (P (46, 42)); pl.lineTo (P (74, 42)); g.strokePath (pl, st);
        juce::Path gr; gr.startNewSubPath (P (44, 60)); gr.lineTo (P (76, 60));
        juce::Path dashed; const float dl[2] = { 6.f * s, 6.f * s };
        juce::PathStrokeType (w).createDashedStroke (dashed, gr, dl, 2); g.fillPath (dashed);
        juce::Path k; k.startNewSubPath (P (46, 80)); k.cubicTo (P (52, 72), P (68, 72), P (74, 80)); g.strokePath (k, st);
    }
    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15171b), 0, 0, juce::Colour (0xff101114), 0, 520, false)); g.fillAll();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), 500.f, 218.f, juce::Colours::transparentWhite, 500.f + 520.f, 218.f, true)); g.fillAll();
        drawTriode (g, { 18.f, 14.f, 28.f, 28.f });
        auto lbl = [&] (const juce::String& t, juce::Rectangle<int> r, juce::Justification j) { g.setColour (cDim); g.setFont (F (11.f)); g.drawText (t, r, j, false); };
        lbl ("IN", { 24, 386, 36, 14 }, juce::Justification::centred); lbl ("OUT", { 940, 386, 36, 14 }, juce::Justification::centred);
        lbl ("INPUT", { 143, 215, 100, 14 }, juce::Justification::centredLeft);
        lbl ("LOW CUT", { 143, 300, 100, 14 }, juce::Justification::centredLeft);
        if (activeMode() != 0) lbl ("CHANNEL", { 143, 130, 100, 14 }, juce::Justification::centredLeft);
        lbl ("DRIVE", { 343, 162, 170, 14 }, juce::Justification::centred);
        lbl ("GAIN", { 571, 175, 128, 14 }, juce::Justification::centred);
        lbl ("OUTPUT", { 739, 175, 128, 14 }, juce::Justification::centred);
        g.setColour (cText); g.setFont (F (17.f, true));
        g.drawText (driveText(), juce::Rectangle<int> (343, 352, 170, 22), juce::Justification::centred, false);
        g.drawText (juce::String ((int) std::lround (gain.getValue())), juce::Rectangle<int> (571, 330, 128, 22), juce::Justification::centred, false);
        g.drawText (juce::String (out.getValue(), 1), juce::Rectangle<int> (739, 330, 128, 22), juce::Justification::centred, false);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (24, 470, 952, 1);
        lbl ("MODEL", { 24, 478, 50, 28 }, juce::Justification::centredLeft);
        lbl ("INPUT TRANSFORMER", { 176, 478, 140, 28 }, juce::Justification::centredLeft);
        lbl ("OUTPUT TRANSFORMER", { 470, 478, 150, 28 }, juce::Justification::centredLeft);
    }
    int activeMode() { return getChoice ("mode"); }
    juce::String driveText() { const double v = drive.getValue(); return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }

    void resized() override
    {
        about.setBounds (10, 8, 120, 40);
        prevB.setBounds (126, 13, 22, 30); presetB.setBounds (148, 11, 190, 34); nextB.setBounds (338, 13, 22, 30);
        abA.setBounds (372, 11, 34, 34); abCopy.setBounds (406, 13, 26, 30); abB.setBounds (432, 11, 34, 34);
        byp.setBounds (478, 10, 36, 36);
        qB.setBounds (880, 11, 100, 34); osB.setBounds (800, 11, 78, 34); autoB.setBounds (710, 11, 86, 34); modeB.setBounds (612, 11, 96, 34);
        latency.setBounds (540, 11, 70, 34);
        chB.setBounds (133, 148, 90, 34); linkB.setBounds (227, 148, 62, 34);
        inTabs.setBounds (143, 234, 116, 34); phaseB.setBounds (273, 235, 32, 32);
        hpfTabs.setBounds (143, 318, 168, 34);
        drive.setBounds (343, 176, 170, 170); driveBar.setBounds (520, 251, 20, 20);
        gain.setBounds (571, 194, 128, 128); out.setBounds (739, 194, 128, 128);
        inPk.setBounds (22, 122, 40, 20); outPk.setBounds (938, 122, 40, 20);
        inM.setBounds (35, 148, 14, 230); outM.setBounds (951, 148, 14, 230);
        modelB.setBounds (72, 474, 90, 34); tr1B.setBounds (316, 474, 150, 34); tr2B.setBounds (624, 474, 150, 34);
        advB.setBounds (872, 474, 104, 34);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        // segments MIC|LINE : fond uni, selection plus claire
        (void) g;
    }

    //---------------- rafraichissement (30 Hz)
    static float mapDb (float db, float lo, float hi) { return juce::jlimit (0.f, 1.f, (db - lo) / (hi - lo)); }
    void refresh()
    {
        const auto mode = getChoice ("mode");
        const juce::StringArray modes { "Stereo", "L/R", "M/S" }, osn { "1x", "2x", "4x" }, qn { "Max", "Normal", "Eco" }, hp { "OFF", "80 Hz", "160 Hz" };
        const juce::StringArray mdl { "Neutral", "Faithful", "Classic" }, t1 { "OEP A262A3E", "Lundahl LL1528" }, t2 { "OEP A262A2E", "Lundahl LL5402" };
        modeB.text = modes[mode]; osB.text = osn[getChoice ("os")]; qB.text = qn[getChoice ("quality")];
        autoB.toggled = getBool ("auto"); const bool bypassed = getBool ("bypass"); byp.toggled = ! bypassed;
        abA.toggled = p.getABSlot() == 0; abB.toggled = p.getABSlot() == 1;
        abCopy.text = juce::String::fromUTF8 (p.getABSlot() == 0 ? "\xe2\x96\xb8" : "\xe2\x97\x82");
        presetB.text = p.currentPresetName;
        modelB.text = mdl[getChoice ("model")]; tr1B.text = t1[getChoice ("tr1")]; tr2B.text = t2[getChoice ("tr2")];
        chB.setVisible (mode != 0); linkB.setVisible (mode != 0); linkB.toggled = getBool ("link");
        if (mode == 0) curCh = 0;
        chB.text = mode == 2 ? (curCh == 0 ? "Mid" : "Side") : (curCh == 0 ? "Left" : "Right");
        const auto cur = activeCh();
        const bool line = getChoice ("inp" + juce::String (cur)) == 1;
        inTabs.setIndex (line ? 1 : 0); phaseB.toggled = getBool ("phase");
        hpfTabs.setIndex (getChoice ("hpf" + juce::String (cur)));
        latency.setText (juce::String (p.latencyNow.load()) + " smp", juce::dontSendNotification);
        if (cur != boundCh) { boundCh = cur; rebind(); }
        // mesures
        const float ip = juce::jmax (p.inPeak[0].exchange (0.f), p.inPeak[1].exchange (0.f));
        const float op = juce::jmax (p.outPeak[0].exchange (0.f), p.outPeak[1].exchange (0.f));
        auto relax = [] (float& cur, float tgt) { cur = tgt > cur ? tgt : cur * 0.88f + tgt * 0.12f; };
        relax (inLv, mapDb (20.f * std::log10 (ip + 1e-6f), -48.f, 0.f)); relax (outLv, mapDb (20.f * std::log10 (op + 1e-6f), -48.f, 0.f));
        const float o = p.threshOrange.load(), r = p.threshRed.load(), L = p.driveLevelDb.exchange (-99.f);
        const float x = L - o; float f;
        if (x <= 0) f = juce::jmax (0.f, 0.78f + x / 36.f * 0.78f); else f = juce::jmin (1.f, 0.78f + 0.22f * x / juce::jmax (1.f, r - o));
        relax (drLv, f);
        auto txt = [] (float lin) { return lin < 1e-5f ? juce::String ("-inf") : juce::String (20.f * std::log10 (lin), 1); };
        const float ih = p.inHold.load(), oh = p.outHold.load();
        if (bypassed) { inLv = outLv = drLv = 0.f; inPk.text = outPk.text = "--"; inPk.baseColour = outPk.baseColour = cDim; }
        else
        {
            inPk.text = txt (ih); outPk.text = txt (oh);
            inPk.baseColour = ih >= 1.f ? juce::Colour (0xffe5534b) : cDim; outPk.baseColour = oh >= 1.f ? juce::Colour (0xffe5534b) : cDim;
        }
        inPk.repaint(); outPk.repaint();
        for (auto* b : { &linkB, &about, &prevB, &presetB, &nextB, &abA, &abCopy, &abB, &byp, &modeB, &autoB, &osB, &qB, &chB, &phaseB, &modelB, &tr1B, &tr2B, &advB })
            b->sync();
        inM.setLevel (inLv); outM.setLevel (outLv);
        inM.setHold (bypassed ? 0.f : mapDb (20.f * std::log10 (ih + 1e-6f), -48.f, 0.f)); outM.setHold (bypassed ? 0.f : mapDb (20.f * std::log10 (oh + 1e-6f), -48.f, 0.f)); driveBar.setLevel (drLv);
        repaint (0, 120, 1000, 280);
        if (aboutP.isVisible()) aboutP.repaint();
    }
};

//==============================================================================
PreTAudioProcessorEditor::PreTAudioProcessorEditor (PreTAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    root = std::make_unique<Root> (*this);
    addAndMakeVisible (*root);
    constrainer.setFixedAspectRatio (1000.0 / 520.0);
    constrainer.setSizeLimits (500, 260, 2000, 1040);
    setConstrainer (&constrainer);
    setResizable (true, false);
    grip = std::make_unique<juce::ResizableCornerComponent> (this, &constrainer);
    grip->setLookAndFeel (&root->lnf);
    addAndMakeVisible (*grip);
    int w = juce::jlimit (500, 2000, p.uiWidth);
    setSize (w, (int) std::lround (w * 520.0 / 1000.0));
    root->refresh();
    startTimerHz (30);
}

void PreTAudioProcessorEditor::showPanel (int w)
{
    root->togglePanel (w == 1 ? (juce::Component*) &root->presetP : w == 2 ? (juce::Component*) &root->aboutP : (juce::Component*) &root->advP);
}

PreTAudioProcessorEditor::~PreTAudioProcessorEditor()
{
    stopTimer();
    grip->setLookAndFeel (nullptr);
    grip.reset();
}

void PreTAudioProcessorEditor::resized()
{
    const double sc = getWidth() / 1000.0;
    root->setTransform (juce::AffineTransform::scale ((float) sc));
    root->setBounds (0, 0, 1000, 520);
    grip->setBounds (getWidth() - 20, getHeight() - 20, 20, 20);
    proc.uiWidth = getWidth(); proc.uiHeight = getHeight();
}

void PreTAudioProcessorEditor::timerCallback() { root->refresh(); }
