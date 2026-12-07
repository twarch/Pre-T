// Verifie le plugin : gain a 1 kHz (auto gain), latence, CPU, bypass, modes
#include "PluginProcessor.h"
#include <chrono>
#include <cstdio>
static double run (PreTAudioProcessor& p, float freq, float amp, int blocks, double& cpu)
{
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb; double sum = 0; long cnt = 0; long n0 = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < blocks; ++k)
    {
        for (int i = 0; i < 512; ++i) { auto v = amp * std::sin (2.0 * M_PI * freq * (double) (n0 + i) / 48000.0); b.setSample (0, i, (float) v); b.setSample (1, i, (float) v); }
        n0 += 512; p.processBlock (b, mb);
        if (k > blocks / 2) for (int i = 0; i < 512; ++i) { sum += b.getSample (0, i) * b.getSample (0, i); ++cnt; }
    }
    cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (blocks * 512 / 48000.0);
    return 10.0 * std::log10 (sum / cnt / (0.5 * amp * amp) + 1e-30);
}
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    PreTAudioProcessor p; p.prepareToPlay (48000, 512);
    double cpu;
    for (int gpos : { 3, 7, 11 })
    {
        auto* g = p.apvts.getParameter ("gain0"); g->setValueNotifyingHost (g->convertTo0to1 ((float) gpos));
        juce::Thread::sleep (300);   // laisse le thread de calcul publier la config
        double db = run (p, 1000.f, 0.01f, 400, cpu);
        std::printf ("gain pos %2d : 1 kHz -40 dBFS -> %+.2f dB (auto gain), latence %d, cpu %.1f%%\n", gpos, db, p.latencyNow.load(), cpu * 100);
    }
    double db = run (p, 1000.f, 0.3f, 400, cpu);
    std::printf ("0.3 amp : %+.2f dB, thresholds orange %.1f red %.1f\n", db, p.threshOrange.load(), p.threshRed.load());
    auto* m = p.apvts.getParameter ("mode"); m->setValueNotifyingHost (m->convertTo0to1 (2.f));
    juce::Thread::sleep (300);
    db = run (p, 1000.f, 0.01f, 400, cpu);
    std::printf ("M/S : %+.2f dB cpu %.1f%%\n", db, cpu * 100);
    // reactivite : changement d'oversampling -> nouvelle latence
    { auto* o = p.apvts.getParameter ("os"); o->setValueNotifyingHost (o->convertTo0to1 (2.f));
      juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb; b.clear();
      auto t0 = std::chrono::steady_clock::now(); int k = 0;
      while (p.latencyNow.load() != 47 && k < 2000) { p.processBlock (b, mb); juce::Thread::sleep (1); ++k; }
      std::printf ("os 4x applique apres %.0f ms (latence %d)\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(), p.latencyNow.load()); }
    // link L/R
    { auto* md = p.apvts.getParameter ("mode"); md->setValueNotifyingHost (md->convertTo0to1 (1.f));
      p.syncLinked(); juce::Thread::sleep (50);
      auto* g0 = p.apvts.getParameter ("gain0"); g0->setValueNotifyingHost (g0->convertTo0to1 (10.f));
      p.syncLinked(); juce::Thread::sleep (100);
      std::printf ("link: gain0=%.1f gain1=%.1f\n", p.apvts.getRawParameterValue ("gain0")->load(), p.apvts.getRawParameterValue ("gain1")->load()); }
    return 0;
}
