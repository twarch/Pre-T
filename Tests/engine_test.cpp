// Banc de test du moteur : lit un float32 mono, ecrit la sortie. Utilise pour comparer au JSFX.
// usage : engine_test in.f32 out.f32 mode gpos hpf pot tr1 tr2 model os quality zs zl l1 l2 rin rout kpol
#include "../Source/G9Engine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

int main (int argc, char** argv)
{
    if (argc < 19) { std::fprintf (stderr, "usage\n"); return 1; }
    std::vector<float> in;
    { FILE* f = std::fopen (argv[1], "rb"); float t[4096]; size_t r; while ((r = std::fread (t, 4, 4096, f)) > 0) in.insert (in.end(), t, t + r); std::fclose (f); }
    g9::Settings s;
    s.mode = std::atoi (argv[3]); s.gpos = std::atoi (argv[4]); s.hpf = std::atoi (argv[5]); s.pot = std::atof (argv[6]);
    s.tr1 = std::atoi (argv[7]); s.tr2 = std::atoi (argv[8]); s.model = std::atoi (argv[9]); s.os = std::atoi (argv[10]);
    s.quality = std::atoi (argv[11]); s.zs = std::atof (argv[12]); s.zl = std::atof (argv[13]);
    s.l1 = std::atof (argv[14]); s.l2 = std::atof (argv[15]);
    const double rin = std::atof (argv[16]), rout = std::atof (argv[17]), kpol = std::atof (argv[18]);
    const double kin = 0.7746 * std::sqrt (2.0) * std::pow (10.0, rin / 20.0), kout = 0.7746 * std::sqrt (2.0) * std::pow (10.0, rout / 20.0);
    auto t0 = std::chrono::steady_clock::now();
    auto cfg = g9::buildConfig (s);
    auto t1 = std::chrono::steady_clock::now();
    std::fprintf (stderr, "build %.2f ms, gain1k %.2f dB (pot5 %.2f), ok=%d\n",
                  std::chrono::duration<double, std::milli> (t1 - t0).count(), cfg->gainDb1k, cfg->gainDb1kPot5, (int) cfg->ok);
    g9::Circuit c; c.setConfig (cfg, false);
    std::vector<float> out (in.size());
    long its = 0;
    for (size_t n = 0; n < in.size(); ++n) { out[n] = (float) (c.process (in[n] * kin) / kout * kpol); its += c.lastIterations(); }
    auto t2 = std::chrono::steady_clock::now();
    double sec = std::chrono::duration<double> (t2 - t1).count();
    std::fprintf (stderr, "run %.3f s for %.3f s audio (%.1f%% of realtime), avg newton %.2f\n", sec, in.size() / s.sampleRate, 100.0 * sec / (in.size() / s.sampleRate), (double) its / in.size());
    FILE* f = std::fopen (argv[2], "wb"); std::fwrite (out.data(), 4, out.size(), f); std::fclose (f);
    return 0;
}
