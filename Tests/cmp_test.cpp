// cmp_test in.f32 out.f32 gain driveDb os(0,1,2) : rend le plugin (Stereo, auto gain OFF) pour comparer au JSFX
#include "PluginProcessor.h"
#include <cstdio>
int main (int argc, char** a)
{
    juce::ScopedJuceInitialiser_GUI init;
    PreTAudioProcessor p; p.prepareToPlay (48000, 512);
    auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("auto", 0); set ("gain0", (float) std::atof (a[3])); set ("drive0", (float) std::atof (a[4])); set ("os", (float) std::atoi (a[5]));
    if (argc > 7) { set ("model", (float) std::atoi (a[6])); set ("tr1", (float) std::atoi (a[7])); set ("tr2", (float) std::atoi (a[7])); set ("phase", 0); }
    juce::Thread::sleep (400);
    std::vector<float> in; { FILE* f = std::fopen (a[1], "rb"); float t[4096]; size_t r; while ((r = std::fread (t, 4, 4096, f)) > 0) in.insert (in.end(), t, t + r); std::fclose (f); }
    std::vector<float> out (in.size()); juce::MidiBuffer mb;
    for (size_t n = 0; n + 512 <= in.size(); n += 512)
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; i < 512; ++i) { b.setSample (0, i, in[n + (size_t) i]); b.setSample (1, i, in[n + (size_t) i]); }
        p.processBlock (b, mb);
        for (int i = 0; i < 512; ++i) out[n + (size_t) i] = b.getSample (0, i);
    }
    FILE* f = std::fopen (a[2], "wb"); std::fwrite (out.data(), 4, out.size(), f); std::fclose (f); return 0;
}
