// Moteur du circuit Pre-T (un canal) : modele complet MNA / methode DK, sans JUCE.
// Port C++ du JSFX : meme algorithme (compagnons trapezoidaux, Newton par echantillon sur 10 ports
// non lineaires : 4 triodes x (Ip, Ig) + 2 inductances de magnetisation a flux non lineaire).
#pragma once
#include "G9Gen.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <memory>

#ifndef M_PI
 #define M_PI 3.14159265358979323846
#endif

namespace g9
{
using namespace g9gen;

constexpr int NS = 48;                         // taille max de la matrice nodale
constexpr int M  = 2 * NT + NF;                // ports non lineaires
constexpr int P  = NC + NLI + 1;               // entrees du systeme d'etat (condos, selfs, source)
constexpr int Q  = M + NC + NLI + NF + 1;      // observations
constexpr int NSTATE = NC + NLI;

//==============================================================================
// Reglages d'un circuit (un canal)
struct Settings
{
    int mode = 1;              // 0 = Mic, 1 = Line
    int gpos = 7;              // position du commutateur de gain, 1..11
    int hpf = 0;               // 0 = off, 1 = 80 Hz (C8), 2 = 160 Hz (C9)
    double pot = 5.0;          // potentiometre de sortie 0..10
    int tr1 = 1, tr2 = 1;      // 0 = OEP, 1 = Lundahl
    int model = 0;             // 0 = Neutral, 1 = Faithful
    double zs = 100.0;         // impedance source
    double zl = 10000.0;       // impedance de charge
    double l1 = 1.0, l2 = 1.0; // echelles d'inductance TR1 / TR2
    int quality = 1;           // 0 = Max, 1 = Normal, 2 = Eco
    int os = 2;                // 1, 2 ou 4
    double sampleRate = 48000.0;
    double vht = 245.0;

    bool operator== (const Settings& o) const
    {
        return mode == o.mode && gpos == o.gpos && hpf == o.hpf && pot == o.pot && tr1 == o.tr1 && tr2 == o.tr2
            && model == o.model && zs == o.zs && zl == o.zl && l1 == o.l1 && l2 == o.l2 && quality == o.quality
            && os == o.os && sampleRate == o.sampleRate && vht == o.vht;
    }
    bool operator!= (const Settings& o) const { return ! (*this == o); }

    // meme topologie nodale (les etats dynamiques restent valables apres un changement de config)
    bool sameTopology (const Settings& o) const
    {
        return mode == o.mode && gpos == o.gpos && hpf == o.hpf && tr1 == o.tr1 && tr2 == o.tr2
            && model == o.model && os == o.os && sampleRate == o.sampleRate && vht == o.vht;
    }
};

inline Env derive (const Settings& s)
{
    Env e;
    e.rsh = s.zs * 0.5;
    e.rlh = s.zl * 0.5;
    e.vht = s.vht;
    const auto& t1 = TR1[s.tr1];
    e.tr1_rp = t1.rp; e.tr1_llk = t1.llk; e.tr1_rc = t1.rc; e.tr1_rs = t1.rs; e.tr1_cs = t1.cx; e.tr1_n = t1.n;
    e.tr1_lamk = t1.lamk; e.tr1_lams = t1.lams; e.tr1_lm = t1.lm * s.l1; e.tr1_p = t1.p; e.tr1_lamm = t1.lamm;
    const auto& t2 = TR2[s.tr2];
    e.tr2_rp = t2.rp; e.tr2_llk = t2.llk; e.tr2_rc = t2.rc; e.tr2_rs = t2.rs; e.tr2_cp = t2.cx; e.tr2_n = t2.n;
    e.tr2_lamk = t2.lamk; e.tr2_lams = t2.lams; e.tr2_lm = t2.lm * s.l2; e.tr2_p = t2.p; e.tr2_lamm = t2.lamm;
    if (s.model == 2)   // Classic : ancien JSFX (v1), inductances faibles, sans terme de permeabilite initiale
    {
        static const double lm1[2] = { 0.5, 3.0 }, lm2[2] = { 2.0, 12.0 };
        e.tr1_lm = lm1[s.tr1] * s.l1; e.tr2_lm = lm2[s.tr2] * s.l2;
        e.tr1_p = 0; e.tr2_p = 0;
    }
    else if (s.model == 0)   // Neutral : inductance sans saturation de permeabilite initiale, fuites et capas reduites
    {
        e.tr1_p = 0; e.tr2_p = 0;
        e.tr1_llk *= 0.3; e.tr2_llk *= 0.3;
        e.tr1_cs *= 0.5;  e.tr2_cp *= 0.5;
    }
    e.r_att = s.gpos <= 4 ? ATT_R[s.gpos] : 1e12;
    e.c8v = s.hpf == 1 ? 10e-9 : 0.0;
    e.c9v = s.hpf == 2 ? 22e-9 : 0.0;
    double x = std::pow (s.pot / 10.0, 2.74);
    x = std::min (std::max (x, 1e-4), 1.0 - 1e-4);
    e.rtw = 47e3 * (1.0 - x);
    e.rwb = 47e3 * x;
    return e;
}

//==============================================================================
// Fonctions transcendantes : la libm est plus rapide que des polynomes maison (mesure)
namespace fastmath
{
inline double exp (double x) { return std::exp (x); }
inline double log1p (double e) { return std::log1p (e); }
inline double pow (double x, double a) { return std::pow (x, a); }
}

// Triode de Koren (12AU7) + courant de grille. Sorties : Ip, dIp/dvgk, dIp/dvpk, Ig, dIg/dvgk
struct KorenOut { double Ip, dIpg, dIpp, Ig, dIgg; };

inline KorenOut koren (double vgk, double vpk)
{
    constexpr double mu = 21.5, kp = 84.0, kvb = 300.0, kg1 = 1180.0, ex = 1.3;
    constexpr double gg = 6.06e-4, cg = 9.01, xi = 1.358;
    KorenOut o { 0, 0, 0, 0, 0 };
    const double rt = std::sqrt (kvb + vpk * vpk);
    const double u = kp * (1.0 / mu + vgk / rt);
    double spu, sgu;
    if (u > 30.0) { spu = u; sgu = 1.0; }
    else { const double e = fastmath::exp (u); spu = fastmath::log1p (e); sgu = e / (1.0 + e); }
    const double E1 = vpk / kp * spu;
    if (E1 > 0.0)
    {
        const double Pw = fastmath::pow (E1, ex - 1.0);
        o.Ip = 2.0 / kg1 * E1 * Pw;
        const double dI = 2.0 * ex / kg1 * Pw;
        o.dIpg = dI * vpk * sgu / rt;
        o.dIpp = dI * (spu / kp - vpk * vpk * sgu * vgk / (rt * rt * rt));
    }
    const double ug = cg * vgk;
    if (ug > -12.0)
    {
        double base, sgg;
        if (ug > 30.0) { base = ug / cg; sgg = 1.0; }
        else { const double e = fastmath::exp (ug); base = fastmath::log1p (e) / cg; sgg = e / (1.0 + e); }
        if (base > 0.0)
        {
            const double Pw = fastmath::pow (base, xi - 1.0);
            o.Ig = gg * base * Pw;
            o.dIgg = gg * xi * Pw * sgg;
        }
    }
    return o;
}

//==============================================================================
// Configuration calculee (immuable) : matrices du systeme d'etat et etat initial
struct Config
{
    Settings st;
    double Tstep = 0;
    int itmax = 10;
    double tolA = 1e-8, tolR = 1e-3;
    double h[Q][P];      // observations -> entrees (condos, selfs, source)
    double hc[Q];
    double hi[Q][M];     // observations -> courants non lineaires
    double kx[M][M];
    double caG[NC], inG[NLI];
    double fL0[NF], fLk[NF], fLs[NF], fP[NF], fM[NF];
    double state0[NSTATE], flam0[NF], iv0[M];
    double gainDb1k = 0;      // gain petit signal a 1 kHz au reglage courant (dB)
    double gainDb1kPot5 = 0;  // idem avec le potentiometre de sortie a 5 (reference de l'auto gain)
    bool ok = true;
};

namespace detail
{
struct Build
{
    double A[NS][NS], Ai[NS][NS], Wk[NS][NS];
    double rhsc[NS], yd[NS], tmp[NS], yl[NS], rhs[NS];
    int alias[NODECOUNT], idxm[NODECOUNT];
    int nn = 0, nxi = 0, n = 0;
    bool dcm = false, haveDc = false;
    double Tstep = 0;
    int nc = 0, nli = 0, nf = 0, nt = 0;
    int caA[NC], caB[NC]; double caG[NC], caS[NC];
    int inA[NLI], inB[NLI]; double inG[NLI], inI[NLI];
    int fA[NF], fB[NF]; double fL0[NF], fLk[NF], fLs[NF], fP[NF], fM[NF];
    int tP[NT], tG[NT], tK[NT];

    int ix (int node) const { return idxm[alias[node]]; }
    double vd (int a) const { return a >= 0 ? yd[a] : 0.0; }

    void clear()
    {
        std::memset (A, 0, sizeof (A));
        std::memset (rhsc, 0, sizeof (rhsc));
        nc = nli = nf = nt = nxi = 0;
    }
    void stg (int a, int b, double g)
    {
        if (a >= 0) A[a][a] += g;
        if (b >= 0) A[b][b] += g;
        if (a >= 0 && b >= 0) { A[a][b] -= g; A[b][a] -= g; }
    }
    void R (int a, int b, double r) { stg (a, b, 1.0 / r); }
    void C (int a, int b, double c)
    {
        const double g = 2.0 * c / Tstep;
        if (! dcm) stg (a, b, g);
        caA[nc] = a; caB[nc] = b; caG[nc] = g;
        caS[nc] = haveDc ? g * (vd (a) - vd (b)) : 0.0;
        ++nc;
    }
    void L (int a, int b, double l)
    {
        const double g = Tstep / (2.0 * l);
        if (dcm) stg (a, b, 1e3); else stg (a, b, g);
        const double dv = haveDc ? vd (a) - vd (b) : 0.0;
        inA[nli] = a; inB[nli] = b; inG[nli] = g; inI[nli] = 1e3 * dv - g * dv;
        ++nli;
    }
    void FL (int a, int b, double l0, double lk, double ls, double pp, double lmm)
    {
        if (dcm) stg (a, b, 1e3);
        fA[nf] = a; fB[nf] = b; fL0[nf] = l0; fLk[nf] = lk; fLs[nf] = ls; fP[nf] = pp; fM[nf] = lmm;
        ++nf;
    }
    void XF (int np, int nm, int sp, int sm, double nr)
    {
        const int j = nn + nxi; ++nxi;
        if (np >= 0) { A[np][j] += 1; A[j][np] -= nr; }
        if (nm >= 0) { A[nm][j] -= 1; A[j][nm] += nr; }
        if (sp >= 0) { A[sp][j] -= 1 / nr; A[j][sp] += 1; }
        if (sm >= 0) { A[sm][j] += 1 / nr; A[j][sm] -= 1; }
    }
    void VS (int a, int b, double v)
    {
        const int j = nn + nxi; ++nxi;
        if (a >= 0) { A[a][j] += 1; A[j][a] += 1; }
        if (b >= 0) { A[b][j] -= 1; A[j][b] -= 1; }
        rhsc[j] = v;
    }
    void TRI (int p, int g, int k) { tP[nt] = p; tG[nt] = g; tK[nt] = k; ++nt; }

    // Gauss avec pivot : resout (copie de Mb) x = bb
    void gsolve (const double (*Mb)[NS], const double* bb, double* xb, int nsz)
    {
        for (int i = 0; i < nsz; ++i) { for (int j = 0; j < nsz; ++j) Wk[i][j] = Mb[i][j]; tmp[i] = bb[i]; }
        for (int c = 0; c < nsz; ++c)
        {
            int p = c; double mx = std::abs (Wk[c][c]);
            for (int i = c + 1; i < nsz; ++i) { const double t = std::abs (Wk[i][c]); if (t > mx) { mx = t; p = i; } }
            if (p != c)
            {
                for (int j = c; j < nsz; ++j) std::swap (Wk[c][j], Wk[p][j]);
                std::swap (tmp[c], tmp[p]);
            }
            for (int i = c + 1; i < nsz; ++i)
            {
                const double f = Wk[i][c] / Wk[c][c];
                if (f != 0.0) { for (int j = c; j < nsz; ++j) Wk[i][j] -= f * Wk[c][j]; tmp[i] -= f * tmp[c]; }
            }
        }
        for (int i = nsz - 1; i >= 0; --i)
        {
            double t = tmp[i];
            for (int j = i + 1; j < nsz; ++j) t -= Wk[i][j] * xb[j];
            xb[i] = t / Wk[i][i];
        }
    }
    // inverse de A (nsz x nsz) dans Ai
    void ginv (int nsz)
    {
        for (int i = 0; i < nsz; ++i) for (int j = 0; j < nsz; ++j) { Wk[i][j] = A[i][j]; Ai[i][j] = (i == j) ? 1.0 : 0.0; }
        for (int c = 0; c < nsz; ++c)
        {
            int p = c; double mx = std::abs (Wk[c][c]);
            for (int i = c + 1; i < nsz; ++i) { const double t = std::abs (Wk[i][c]); if (t > mx) { mx = t; p = i; } }
            if (p != c)
                for (int j = 0; j < nsz; ++j) { std::swap (Wk[c][j], Wk[p][j]); std::swap (Ai[c][j], Ai[p][j]); }
            const double piv = 1.0 / Wk[c][c];
            for (int j = 0; j < nsz; ++j) { Wk[c][j] *= piv; Ai[c][j] *= piv; }
            for (int i = 0; i < nsz; ++i)
            {
                if (i == c) continue;
                const double f = Wk[i][c];
                if (f != 0.0) for (int j = 0; j < nsz; ++j) { Wk[i][j] -= f * Wk[c][j]; Ai[i][j] -= f * Ai[c][j]; }
            }
        }
    }

    // point de repos DC : Newton avec amortissement (A contient la matrice lineaire DC)
    void dcsolve (const Env& e)
    {
        const int nsz = n;
        double Alin[NS][NS];
        std::memcpy (Alin, A, sizeof (A));
        for (int i = 0; i < nsz; ++i) yd[i] = 0.0;
        for (int nd = 0; nd < NODECOUNT; ++nd)
            if (nd != N_GND && alias[nd] == nd && idxm[nd] >= 0) yd[idxm[nd]] = SEED[nd];
        yd[ix (N_HT)] = e.vht;
        int it = 0; bool done = false;
        while (! done && it < 300)
        {
            std::memcpy (A, Alin, sizeof (A));
            for (int i = 0; i < nsz; ++i) rhs[i] = rhsc[i];
            for (int i = 0; i < nn; ++i) A[i][i] += 1e-12;
            for (int k = 0; k < nt; ++k)
            {
                const int pn = tP[k], gn = tG[k], kn = tK[k];
                const double vgk = vd (gn) - vd (kn), vpk = vd (pn) - vd (kn);
                const auto ko = koren (vgk, vpk);
                const double gm = ko.dIpg, gp = ko.dIpp, gg = ko.dIgg;
                const double i0p = ko.Ip - gm * vgk - gp * vpk, i0g = ko.Ig - gg * vgk;
                if (pn >= 0)
                {
                    if (gn >= 0) A[pn][gn] += gm;
                    if (kn >= 0) A[pn][kn] += -gm - gp;
                    A[pn][pn] += gp; rhs[pn] -= i0p;
                }
                if (kn >= 0)
                {
                    if (gn >= 0) A[kn][gn] -= gm;
                    A[kn][kn] += gm + gp;
                    if (pn >= 0) A[kn][pn] -= gp;
                    rhs[kn] += i0p;
                }
                if (gn >= 0)
                {
                    A[gn][gn] += gg; if (kn >= 0) A[gn][kn] -= gg; rhs[gn] -= i0g;
                }
                if (kn >= 0)
                {
                    A[kn][kn] += gg; if (gn >= 0) A[kn][gn] -= gg; rhs[kn] += i0g;
                }
            }
            gsolve (A, rhs, yl, nsz);
            double mxd = 0;
            for (int i = 0; i < nn; ++i) mxd = std::max (mxd, std::abs (yl[i] - yd[i]));
            const double sc = mxd > 15 ? 15 / mxd : 1.0;
            for (int i = 0; i < nsz; ++i) yd[i] += sc * (yl[i] - yd[i]);
            if (sc == 1.0 && mxd < 1e-9) done = true;
            ++it;
        }
    }
};

// Analyse AC petit signal (gain a une frequence) : meme netlist, empreintes complexes
struct AcStamp
{
    using cd = std::complex<double>;
    const Build& b;
    cd s;
    cd A[NS][NS]; cd rhs[NS];
    int nxi = 0;
    AcStamp (const Build& bb, double f) : b (bb), s (0.0, 2.0 * M_PI * f)
    {
        for (int i = 0; i < NS; ++i) { rhs[i] = 0; for (int j = 0; j < NS; ++j) A[i][j] = 0; }
    }
    int ix (int node) const { return b.ix (node); }
    void stg (int a, int bb, cd g)
    {
        if (a >= 0) A[a][a] += g;
        if (bb >= 0) A[bb][bb] += g;
        if (a >= 0 && bb >= 0) { A[a][bb] -= g; A[bb][a] -= g; }
    }
    void R (int a, int bb, double r) { stg (a, bb, 1.0 / r); }
    void C (int a, int bb, double c) { stg (a, bb, s * c); }
    void L (int a, int bb, double l) { stg (a, bb, 1.0 / (s * l)); }
    void FL (int a, int bb, double l0, double, double, double pp, double) { stg (a, bb, 1.0 / (s * l0 / (1.0 + pp))); }
    void XF (int np, int nm, int sp, int sm, double nr)
    {
        const int j = b.nn + nxi; ++nxi;
        if (np >= 0) { A[np][j] += 1.0; A[j][np] -= nr; }
        if (nm >= 0) { A[nm][j] -= 1.0; A[j][nm] += nr; }
        if (sp >= 0) { A[sp][j] -= 1.0 / nr; A[j][sp] += 1.0; }
        if (sm >= 0) { A[sm][j] += 1.0 / nr; A[j][sm] -= 1.0; }
    }
    void VS (int a, int bb, double)
    {
        const int j = b.nn + nxi; ++nxi;
        if (a >= 0) { A[a][j] += 1.0; A[j][a] += 1.0; }
        if (bb >= 0) { A[bb][j] -= 1.0; A[j][bb] -= 1.0; }
    }
    void TRI (int p, int g, int k)
    {
        const auto ko = koren (b.vd (g) - b.vd (k), b.vd (p) - b.vd (k));
        auto add = [this] (int r, int c, double v) { if (r >= 0 && c >= 0) A[r][c] += v; };
        for (int pass = 0; pass < 2; ++pass)
        {
            const int row = pass == 0 ? p : k; const double sg = pass == 0 ? 1.0 : -1.0;
            add (row, g, sg * ko.dIpg); add (row, k, sg * (-ko.dIpg - ko.dIpp)); add (row, p, sg * ko.dIpp);
        }
        for (int pass = 0; pass < 2; ++pass)
        {
            const int row = pass == 0 ? g : k; const double sg = pass == 0 ? 1.0 : -1.0;
            add (row, g, sg * ko.dIgg); add (row, k, -sg * ko.dIgg);
        }
    }
    // resolution et gain |V(q1)-V(q2)| / vin
    double gainDb (double vin, double zs)
    {
        const int n = b.n;
        const int ipp = ix (N_pinP), ipm = ix (N_pinM), q1 = ix (N_q1), q2 = ix (N_q2);
        const cd iin = vin / zs;
        if (ipp >= 0) rhs[ipp] += iin;
        if (ipm >= 0) rhs[ipm] -= iin;
        for (int c = 0; c < n; ++c)
        {
            int p = c; double mx = std::abs (A[c][c]);
            for (int i = c + 1; i < n; ++i) { const double t = std::abs (A[i][c]); if (t > mx) { mx = t; p = i; } }
            if (p != c) { for (int j = c; j < n; ++j) std::swap (A[c][j], A[p][j]); std::swap (rhs[c], rhs[p]); }
            for (int i = c + 1; i < n; ++i)
            {
                const cd f = A[i][c] / A[c][c];
                if (std::abs (f) > 0) { for (int j = c; j < n; ++j) A[i][j] -= f * A[c][j]; rhs[i] -= f * rhs[c]; }
            }
        }
        cd y[NS];
        for (int i = n - 1; i >= 0; --i)
        {
            cd t = rhs[i];
            for (int j = i + 1; j < n; ++j) t -= A[i][j] * y[j];
            y[i] = t / A[i][i];
        }
        const cd vo = (q1 >= 0 ? y[q1] : cd (0)) - (q2 >= 0 ? y[q2] : cd (0));
        return 20.0 * std::log10 (std::abs (vo) / vin + 1e-30);
    }
};

inline void setupNodes (Build& b, const Settings& s)
{
    for (int i = 0; i < NODECOUNT; ++i) b.alias[i] = i;
    b.alias[N_a1] = s.mode ? (int) N_A : (int) N_pinP;
    b.alias[N_a2] = s.mode ? (int) N_B : (int) N_pinM;
    for (int k = 0; k < SW_COUNT; ++k)
        if (s.gpos == SW_POS[k]) b.alias[SW_NODE[k]] = N_GND;
    if (s.hpf == 0) b.alias[N_T] = N_H;
    int c = 0;
    for (int i = 0; i < NODECOUNT; ++i)
    {
        b.idxm[i] = -1;
        if (i != N_GND && b.alias[i] == i) b.idxm[i] = c++;
    }
    b.nn = c;
}
} // namespace detail

//==============================================================================
// Construit la configuration (lourd : a executer hors du thread audio)
inline std::shared_ptr<Config> buildConfig (const Settings& s, bool withGain = true)
{
    using namespace detail;
    auto cfg = std::make_shared<Config>();
    cfg->st = s;
    auto bp = std::make_unique<Build>();
    Build& b = *bp;
    const Env e = derive (s);
    setupNodes (b, s);
    const int osf = s.os;
    b.Tstep = 1.0 / (s.sampleRate * osf);
    cfg->Tstep = b.Tstep;
    cfg->itmax = s.quality == 0 ? 14 : (s.quality == 1 ? 10 : 1);
    cfg->tolA = s.quality == 0 ? 1e-10 : 1e-8;
    cfg->tolR = s.quality == 0 ? 1e-6 : 1e-3;

    // 1) point de repos DC
    b.dcm = true; b.haveDc = false; b.clear(); netlist (b, e);
    b.n = b.nn + b.nxi;
    b.dcsolve (e);

    // 2) matrice transitoire
    b.dcm = false; b.haveDc = true; b.clear(); netlist (b, e);
    const int n = b.n;
    const int m = M;
    const int ipP = b.ix (N_pinP), ipM = b.ix (N_pinM), iq1 = b.ix (N_q1), iq2 = b.ix (N_q2);
    const double gsrc = 1.0 / s.zs;

    // ports non lineaires
    int nlA[M], nlB[M], vA[M], vB[M];
    double iv[M];
    for (int k = 0; k < NT; ++k)
    {
        nlA[2 * k] = b.tP[k]; nlB[2 * k] = b.tK[k];
        nlA[2 * k + 1] = b.tG[k]; nlB[2 * k + 1] = b.tK[k];
        vA[2 * k] = b.tG[k]; vB[2 * k] = b.tK[k];
        vA[2 * k + 1] = b.tP[k]; vB[2 * k + 1] = b.tK[k];
        const auto ko = koren (b.vd (b.tG[k]) - b.vd (b.tK[k]), b.vd (b.tP[k]) - b.vd (b.tK[k]));
        iv[2 * k] = ko.Ip; iv[2 * k + 1] = ko.Ig;
    }
    for (int k = 0; k < NF; ++k)
    {
        const int r = 2 * NT + k;
        nlA[r] = b.fA[k]; nlB[r] = b.fB[k]; vA[r] = b.fA[k]; vB[r] = b.fB[k]; iv[r] = 0.0;
    }

    b.ginv (n);
    static thread_local double mMx[NS][M];
    for (int r = 0; r < n; ++r)
        for (int sI = 0; sI < m; ++sI)
        {
            const int a = nlA[sI], bb = nlB[sI];
            mMx[r][sI] = (bb >= 0 ? b.Ai[r][bb] : 0.0) - (a >= 0 ? b.Ai[r][a] : 0.0);
        }
    for (int r = 0; r < m; ++r)
        for (int c = 0; c < m; ++c)
        {
            const int a = vA[r], bb = vB[r];
            cfg->kx[r][c] = (a >= 0 ? mMx[a][c] : 0.0) - (bb >= 0 ? mMx[bb][c] : 0.0);
        }
    double yconst[NS];
    for (int r = 0; r < n; ++r) { double sacc = 0; for (int c = 0; c < n; ++c) sacc += b.Ai[r][c] * b.rhsc[c]; yconst[r] = sacc; }

    // observations
    int oA[Q], oB[Q];
    for (int q = 0; q < M; ++q) { oA[q] = vA[q]; oB[q] = vB[q]; }
    for (int k = 0; k < NC; ++k) { oA[M + k] = b.caA[k]; oB[M + k] = b.caB[k]; }
    for (int k = 0; k < NLI; ++k) { oA[M + NC + k] = b.inA[k]; oB[M + NC + k] = b.inB[k]; }
    for (int k = 0; k < NF; ++k) { oA[M + NC + NLI + k] = b.fA[k]; oB[M + NC + NLI + k] = b.fB[k]; }
    oA[Q - 1] = iq1; oB[Q - 1] = iq2;

    auto colv = [&] (int r, int j) -> double
    {
        double sv = 0;
        if (j < NC)
        {
            const int a = b.caA[j], bb = b.caB[j];
            if (a >= 0) sv += b.Ai[r][a];
            if (bb >= 0) sv -= b.Ai[r][bb];
        }
        else if (j < NC + NLI)
        {
            const int a = b.inA[j - NC], bb = b.inB[j - NC];
            if (bb >= 0) sv += b.Ai[r][bb];
            if (a >= 0) sv -= b.Ai[r][a];
        }
        else
        {
            if (ipP >= 0) sv += gsrc * b.Ai[r][ipP];
            if (ipM >= 0) sv -= gsrc * b.Ai[r][ipM];
        }
        return sv;
    };
    for (int q = 0; q < Q; ++q)
    {
        const int a = oA[q], bb = oB[q];
        for (int j = 0; j < P; ++j)
            cfg->h[q][j] = (a >= 0 ? colv (a, j) : 0.0) - (bb >= 0 ? colv (bb, j) : 0.0);
        cfg->hc[q] = (a >= 0 ? yconst[a] : 0.0) - (bb >= 0 ? yconst[bb] : 0.0);
        for (int c = 0; c < M; ++c)
            cfg->hi[q][c] = (a >= 0 ? mMx[a][c] : 0.0) - (bb >= 0 ? mMx[bb][c] : 0.0);
    }
    for (int k = 0; k < NC; ++k) { cfg->caG[k] = b.caG[k]; cfg->state0[k] = b.caS[k]; }
    for (int k = 0; k < NLI; ++k) { cfg->inG[k] = b.inG[k]; cfg->state0[NC + k] = b.inI[k]; }
    for (int k = 0; k < NF; ++k)
    {
        cfg->fL0[k] = b.fL0[k]; cfg->fLk[k] = b.fLk[k]; cfg->fLs[k] = b.fLs[k]; cfg->fP[k] = b.fP[k]; cfg->fM[k] = b.fM[k];
        cfg->flam0[k] = 0.0;
    }
    for (int r = 0; r < M; ++r) cfg->iv0[r] = iv[r];

    // 3) gain petit signal a 1 kHz (pour l'auto gain)
    if (withGain)
    {
        {
            AcStamp ac (b, 1000.0);
            netlist (ac, e);
            cfg->gainDb1k = ac.gainDb (1.0, s.zs);
        }
        if (s.pot == 5.0)
            cfg->gainDb1kPot5 = cfg->gainDb1k;
        else
        {
            Settings s5 = s; s5.pot = 5.0;
            const Env e5 = derive (s5);
            Build b5 = b;   // meme topologie, seule la valeur du potentiometre change
            AcStamp ac (b5, 1000.0);
            netlist (ac, e5);
            cfg->gainDb1kPot5 = ac.gainDb (1.0, s.zs);
        }
    }
    cfg->ok = std::isfinite (cfg->kx[0][0]) && std::isfinite (cfg->h[Q - 1][P - 1]);
    return cfg;
}

//==============================================================================
// Etat temps reel d'un canal (circuit + sur-echantillonnage demi-bande)
class Circuit
{
public:
    void setConfig (std::shared_ptr<const Config> c, bool keepState)
    {
        cfg = std::move (c);
        if (! keepState) resetState();
    }
    const Config* config() const { return cfg.get(); }

    void resetState()
    {
        if (! cfg) return;
        for (int i = 0; i < NSTATE; ++i) st[i] = cfg->state0[i];
        for (int k = 0; k < NF; ++k) flam[k] = cfg->flam0[k];
        for (int r = 0; r < M; ++r) { iv[r] = ivp[r] = ivq[r] = cfg->iv0[r]; }
        std::memset (ubuf, 0, sizeof (ubuf)); std::memset (dbuf, 0, sizeof (dbuf));
        upp[0] = upp[1] = dpp[0] = dpp[1] = 0;
    }

    static int latencySamples (int os) { return os == 1 ? 0 : (os == 2 ? 31 : 47); }

    // un echantillon (tension d'entree du circuit, en volts) -> tension de sortie
    double process (double v)
    {
        const int os = cfg->st.os;
        double y;
        if (os == 1) y = step (v);
        else if (os == 2)
        {
            double a0, a1; up2 (0, v, a0, a1);
            const double c0 = step (a0), c1 = step (a1);
            y = dn2 (0, c0, c1);
        }
        else
        {
            double a0, a1; up2 (0, v, a0, a1);
            double b0, b1, d0, d1, c0, c1;
            up2 (1, a0, b0, b1); d0 = step (b0); d1 = step (b1); c0 = dn2 (1, d0, d1);
            up2 (1, a1, b0, b1); d0 = step (b0); d1 = step (b1); c1 = dn2 (1, d0, d1);
            y = dn2 (0, c0, c1);
        }
        if (! (std::abs (y) < 1.0e6)) { resetState(); y = 0.0; }
        return y;
    }

    int lastIterations() const { return lastIt; }

private:
    void up2 (int sb, double x, double& u0, double& u1)
    {
        double* b = ubuf[sb]; int p = upp[sb]; b[p] = x;
        double se = 0, so = 0;
        for (int i = 0; i < 32; ++i)
        {
            const double bv = b[(p - i) & 31];
            se += HB[2 * i] * bv;
            if (i < 31) so += HB[2 * i + 1] * bv;
        }
        upp[sb] = (p + 1) & 31;
        u0 = 2 * se; u1 = 2 * so;
    }
    double dn2 (int sb, double x0, double x1)
    {
        double* b = dbuf[sb]; int p = dpp[sb];
        b[p] = x0; p = (p + 1) & 63; b[p] = x1;
        double s = 0;
        for (int i = 0; i < 63; ++i) s += HB[i] * b[(p - i) & 63];
        dpp[sb] = (p + 1) & 63;
        return s;
    }

    double step (double vin)
    {
        const Config& c = *cfg;
        double x[P], pv[M], i[M], vv[M], f[M], d[M], Jm[M][M];
        for (int j = 0; j < NSTATE; ++j) x[j] = st[j];
        x[P - 1] = vin;
        for (int r = 0; r < M; ++r)
        {
            double sacc = c.hc[r];
            for (int j = 0; j < P; ++j) sacc += c.h[r][j] * x[j];
            pv[r] = sacc;
        }
        for (int r = 0; r < M; ++r)
        {
            i[r] = 3 * iv[r] - 3 * ivp[r] + ivq[r];
            ivq[r] = ivp[r]; ivp[r] = iv[r];
        }
        const double halfT = 0.5 * c.Tstep;
        int it = 0; bool done = false, big = false;
        while (! done && (it < c.itmax || (big && it < 8)))
        {
            for (int r = 0; r < M; ++r)
            {
                double sacc = pv[r];
                for (int k = 0; k < M; ++k) sacc += c.kx[r][k] * i[k];
                vv[r] = sacc;
            }
            for (int k = 0; k < NT; ++k)
            {
                const auto ko = koren (vv[2 * k], vv[2 * k + 1]);
                f[2 * k] = i[2 * k] - ko.Ip; f[2 * k + 1] = i[2 * k + 1] - ko.Ig;
                for (int cc = 0; cc < M; ++cc)
                {
                    Jm[2 * k][cc] = (cc == 2 * k ? 1.0 : 0.0) - (ko.dIpg * c.kx[2 * k][cc] + ko.dIpp * c.kx[2 * k + 1][cc]);
                    Jm[2 * k + 1][cc] = (cc == 2 * k + 1 ? 1.0 : 0.0) - ko.dIgg * c.kx[2 * k][cc];
                }
            }
            for (int k = 0; k < NF; ++k)
            {
                const int r = 2 * NT + k;
                const double lam = flam[k] + halfT * vv[r];
                const double lx = lam / c.fLk[k], lx2 = lx * lx;
                double lx8 = lam / c.fLs[k]; lx8 = std::min (std::max (lx8, -20.0), 20.0); lx8 = lx8 * lx8; lx8 = lx8 * lx8; lx8 = lx8 * lx8;
                const double lm_ = lam / c.fM[k];
                const double cur = (lam / c.fL0[k]) * (1 + lx2 + lx8) + c.fP[k] * c.fM[k] / c.fL0[k] * std::atan (lm_);
                const double dl = (1.0 / c.fL0[k]) * (1 + 3 * lx2 + 9 * lx8 + c.fP[k] / (1 + lm_ * lm_)) * halfT;
                f[r] = i[r] - cur;
                for (int cc = 0; cc < M; ++cc) Jm[r][cc] = (cc == r ? 1.0 : 0.0) - dl * c.kx[r][cc];
            }
            // elimination de Gauss sans pivot (comme le JSFX)
            double ip[M];
            for (int cc = 0; cc < M; ++cc)
            {
                double pivv = Jm[cc][cc];
                if (std::abs (pivv) < 1e-14) pivv = pivv < 0 ? -1e-14 : 1e-14;
                const double inv = 1.0 / pivv; ip[cc] = inv;
                for (int r = cc + 1; r < M; ++r)
                {
                    const double lf = Jm[r][cc] * inv;
                    for (int c2 = cc + 1; c2 < M; ++c2) Jm[r][c2] -= lf * Jm[cc][c2];
                    f[r] -= lf * f[cc];
                }
            }
            for (int r = M - 1; r >= 0; --r)
            {
                double sacc = f[r];
                for (int c2 = r + 1; c2 < M; ++c2) sacc -= Jm[r][c2] * d[c2];
                d[r] = sacc * ip[r];
            }
            bool ok = true; big = false;
            for (int r = 0; r < M; ++r)
            {
                i[r] -= d[r];
                const double ad = std::abs (d[r]);
                if (ad > c.tolA + c.tolR * std::abs (i[r])) ok = false;
                if (ad > 0.03 * std::abs (i[r]) + 1e-6) big = true;
            }
            done = ok; ++it;
        }
        lastIt = it;
        for (int r = 0; r < M; ++r) iv[r] = i[r];
        double o[Q];
        for (int q = M; q < Q; ++q)
        {
            double sacc = c.hc[q];
            for (int j = 0; j < P; ++j) sacc += c.h[q][j] * x[j];
            for (int k = 0; k < M; ++k) sacc += c.hi[q][k] * i[k];
            o[q] = sacc;
        }
        for (int k = 0; k < NC; ++k) st[k] = 2 * c.caG[k] * o[M + k] - x[k];
        for (int k = 0; k < NLI; ++k) st[NC + k] = x[NC + k] + 2 * c.inG[k] * o[M + NC + k];
        for (int k = 0; k < NF; ++k) flam[k] += c.Tstep * o[M + NC + NLI + k];
        return o[Q - 1];
    }

    std::shared_ptr<const Config> cfg;
    double st[NSTATE] = {}, flam[NF] = {}, iv[M] = {}, ivp[M] = {}, ivq[M] = {};
    double ubuf[2][32] = {}, dbuf[2][64] = {};
    int upp[2] = { 0, 0 }, dpp[2] = { 0, 0 };
    int lastIt = 0;
};
} // namespace g9
