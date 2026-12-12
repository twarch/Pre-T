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
