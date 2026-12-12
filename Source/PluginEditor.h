#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace pt
{
extern const juce::Colour kAccents[6];
extern const char* kAccentNames[6];
struct Theme { static juce::Colour accent; };

// bouton "fantome" : rectangle visible seulement au survol, actif = texte couleur d'accent
class GhostButton : public juce::Component
{
public:
    GhostButton() { setRepaintsOnMouseActivity (true); }
    juce::String text, dim;     // dim : prefixe grise ("Mode")
    float fontSize = 13.f; bool bold = false, segment = false, power = false, left = false, toggled = false, isToggle = false, showCaret = false;
    juce::Colour baseColour { 0xffd9dce1 };
    float leftPad = 10.f;
    bool over = false;
    juce::String shownText; bool shownToggled = false; juce::Colour shownCol;
    void sync() { if (text != shownText || toggled != shownToggled || baseColour != shownCol) { shownText = text; shownToggled = toggled; shownCol = baseColour; repaint(); } }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseMove (const juce::MouseEvent&) override { if (! over) { over = true; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void clearHover() { over = false; repaint(); }
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) { clearHover(); onClick(); } }
};

class Knob : public juce::Slider { public: Knob() { setSliderStyle (juce::Slider::RotaryVerticalDrag); setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0); setMouseDragSensitivity (220); } double origin = 0.0; };

class LevelBar : public juce::Component
{
public:
    explicit LevelBar (bool thin) : thin_ (thin) {}
    void setLevel (float f) { f = juce::jlimit (0.f, 1.f, f); if (std::abs (f - level) > 0.002f) { level = f; repaint(); } }
    void setHold (float f) { f = juce::jlimit (0.f, 1.f, f); if (std::abs (f - hold) > 0.002f) { hold = f; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    bool thin_; float level = 0.f, hold = 0.f;
};

class DriveLed : public juce::Component
{
public:
    void setLevel (float f) { f = juce::jlimit (0.f, 1.f, f); if (std::abs (f - level) > 0.004f) { level = f; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    float level = 0.f;
};

// Choix exclusif en texte avec un trait d'accent qui glisse sous l'entree active
class TabStrip : public juce::Component, private juce::Timer
{
public:
    TabStrip (juce::StringArray l, int cellW) : labels (std::move (l)), cw (cellW) { setSize (cw * labels.size(), 34); setRepaintsOnMouseActivity (true); }
    std::function<void (int)> onSelect;
    void setIndex (int i) { if (! shown) { shown = true; index = i; pos = (float) i; repaint(); return; } if (i != index) { index = i; if (! isTimerRunning()) startTimerHz (60); } else if (! isTimerRunning() && std::abs (pos - (float) index) > 0.001f) startTimerHz (60); }
    void snap() { pos = (float) index; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int h = juce::jlimit (0, labels.size() - 1, e.x / cw); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onSelect) onSelect (juce::jlimit (0, labels.size() - 1, e.x / cw)); }
private:
    void timerCallback() override { pos += ((float) index - pos) * 0.35f; if (std::abs ((float) index - pos) < 0.002f) { pos = (float) index; stopTimer(); } repaint(); }
    juce::StringArray labels; int cw, index = 0, hover = -1; float pos = 0.f; bool shown = false;
};

class Panel : public juce::Component { public: void paint (juce::Graphics&) override; };
}

class PreTAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PreTAudioProcessorEditor (PreTAudioProcessor&);
    ~PreTAudioProcessorEditor() override;
    void resized() override;
    void showPanel (int which);
    void debugOpenMenu();         // ouvre la liste de Model (tests)   // 0 aucun, 1 presets, 2 about, 3 advanced (tests)

private:
    struct Root;
    PreTAudioProcessor& proc;
    std::unique_ptr<Root> root;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::ResizableCornerComponent> grip;
    void timerCallback() override;
    friend struct Root;
};
