// Rend l'editeur dans un PNG sans fenetre : snapshot <out.png> [accentIndex] [panel: none|preset|about|adv] [mode 0-2]
#include "PluginProcessor.h"
#include "PluginEditor.h"
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    PreTAudioProcessor proc;
    proc.prepareToPlay (48000, 512);
    if (argc > 2) proc.accentIndex = juce::String (argv[2]).getIntValue();
    if (argc > 4) if (auto* m = proc.apvts.getParameter ("mode")) m->setValueNotifyingHost (m->convertTo0to1 ((float) juce::String (argv[4]).getIntValue()));
    if (argc > 5) if (auto* m = proc.apvts.getParameter ("drive0")) m->setValueNotifyingHost (m->convertTo0to1 ((float) juce::String (argv[5]).getFloatValue()));
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb;
    for (int k = 0; k < 40; ++k) { for (int i = 0; i < 512; ++i) { auto v = 0.3f * std::sin (0.13f * (float) (i + k * 512)); b.setSample (0, i, v); b.setSample (1, i, v); } proc.processBlock (b, mb); }
    auto* ed = proc.createEditor();
    ed->setSize (1000, 520);
    if (argc > 3) { const juce::String pn (argv[3]); static_cast<PreTAudioProcessorEditor*> (ed)->showPanel (pn == "preset" ? 1 : pn == "about" ? 2 : pn == "adv" ? 3 : 0); }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png; juce::File f (argc > 1 ? argv[1] : "snap.png"); f.deleteFile();
    juce::FileOutputStream os (f); png.writeImageToStream (img, os);

    delete ed;
    return 0;
}
