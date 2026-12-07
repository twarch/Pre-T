// GENERE par tools/gen_cpp.py a partir de tools/g9model.py. Ne pas editer a la main.
#pragma once
namespace g9gen {
enum Node { N_GND, N_pinP, N_pinM, N_A, N_B, N_p1, N_m1, N_x1, N_b1, N_gA, N_N1, N_K1, N_pA, N_gB, N_kB, N_pB, N_M, N_Q5, N_Z, N_X, N_Y, N_P2, N_n8, N_n7, N_n6, N_n5, N_Vr, N_HT, N_H, N_T, N_W, N_U, N_g2, N_k2, N_D, N_O, N_ta, N_p2n, N_m2, N_x2, N_q1, N_q2, N_a1, N_a2, NODECOUNT };
constexpr int NC = 14, NLI = 2, NF = 2, NT = 4;
struct Env { double rsh = 0, rlh = 0, r_att = 0, c8v = 0, c9v = 0, rtw = 0, rwb = 0, vht = 0, tr1_rp = 0, tr1_llk = 0, tr1_rc = 0, tr1_rs = 0, tr1_cs = 0, tr1_n = 0, tr1_lamk = 0, tr1_lams = 0, tr1_lm = 0, tr1_p = 0, tr1_lamm = 0, tr2_rp = 0, tr2_llk = 0, tr2_rc = 0, tr2_rs = 0, tr2_cp = 0, tr2_n = 0, tr2_lamk = 0, tr2_lams = 0, tr2_lm = 0, tr2_p = 0, tr2_lamm = 0; };
struct TrTable { double rp, llk, rc, rs, cx, n, lamk, lams, lm, p, lamm; };
// cx = cs (TR1) ou cp (TR2)
inline const TrTable TR1[2] = {
    { 20.6, 0.0025, 50000.0, 1143.0, 1.2e-10, 6.45, 0.0116, 0.0174, 4.1556, 3.1061, 0.00014956 },
    { 21.0, 0.001, 100000.0, 900.0, 6e-11, 5.0, 0.022, 0.03, 24.934, 3.1061, 0.00028365 },
};
inline const TrTable TR2[2] = {
    { 119.0, 0.008, 100000.0, 20.6, 2e-10, 0.5, 0.0232, 0.0348, 9.495, 15.1262, 0.00016191 },
    { 60.0, 0.0008, 200000.0, 14.0, 1.5e-10, 0.5, 0.02, 0.06, 56.967, 15.1262, 0.00013958 },
};
constexpr int SW_COUNT = 7;
inline const int SW_POS[SW_COUNT] = { 11, 10, 9, 8, 7, 6, 5 };
inline const int SW_NODE[SW_COUNT] = { N_X, N_Y, N_P2, N_n8, N_n7, N_n6, N_n5 };
inline const double ATT_R[5] = { 0, 5600.0, 10000.0, 22000.0, 82000.0 };
inline const double HB[63] = { -2.401525243681e-05, 3.082244408076e-19, 1.090362305618e-04, -3.180358152775e-19, -2.935600810029e-04, -8.653107784116e-19, 6.381063754399e-04, -1.314400974801e-18, -1.222076003196e-03, 8.007955617423e-18, 2.145908571093e-03, -3.396162645034e-18, -3.534414302088e-03, 4.904863860502e-18, 5.543647017155e-03, -6.703030644009e-18, -8.376210429227e-03, 8.731135311826e-18, 1.231558303467e-02, -1.089589275170e-17, -1.780470021177e-02, 1.307601788018e-17, 2.563768528213e-02, -1.513233499227e-17, -3.748938156761e-02, 1.692118389306e-17, 5.772404439432e-02, -1.830947911844e-17, -1.024425087815e-01, 1.918942654710e-17, 3.170728721009e-01, 4.999999672452e-01, 3.170728721009e-01, 1.918942654710e-17, -1.024425087815e-01, -1.830947911844e-17, 5.772404439432e-02, 1.692118389306e-17, -3.748938156761e-02, -1.513233499227e-17, 2.563768528213e-02, 1.307601788018e-17, -1.780470021177e-02, -1.089589275170e-17, 1.231558303467e-02, 8.731135311826e-18, -8.376210429227e-03, -6.703030644009e-18, 5.543647017155e-03, 4.904863860502e-18, -3.534414302088e-03, -3.396162645034e-18, 2.145908571093e-03, 8.007955617423e-18, -1.222076003196e-03, -1.314400974801e-18, 6.381063754399e-04, -8.653107784116e-19, -2.935600810029e-04, -3.180358152775e-19, 1.090362305618e-04, 3.082244408076e-19, -2.401525243681e-05 };
// graines DC (mode Mic, gain 1, pot 5)
inline const double SEED[NODECOUNT] = { 0.0, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 75.810987, 75.810987, 79.359587, 164.226349, -0.000000, 2.277771, 82.603132, 79.359587, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 240.037336, 245.000000, 0.000000, 0.0, 0.000000, -0.000000, -0.000000, 1.927499, 82.085847, 88.237439, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.000000, 0.0, 0.0 };
template <class S> void netlist(S& s, const Env& e) {
    s.R(s.ix(N_pinP), s.ix(N_GND), e.rsh);
    s.R(s.ix(N_pinM), s.ix(N_GND), e.rsh);
    s.R(s.ix(N_pinP), s.ix(N_GND), 6800);
    s.R(s.ix(N_pinM), s.ix(N_GND), 6800);
    s.R(s.ix(N_pinP), s.ix(N_A), 4700);
    s.R(s.ix(N_pinM), s.ix(N_B), 4700);
    s.R(s.ix(N_A), s.ix(N_B), 470);
    s.R(s.ix(N_a1), s.ix(N_p1), e.tr1_rp);
    s.L(s.ix(N_p1), s.ix(N_m1), e.tr1_llk);
    s.R(s.ix(N_m1), s.ix(N_a2), e.tr1_rc);
    s.FL(s.ix(N_m1), s.ix(N_a2), e.tr1_lm, e.tr1_lamk, e.tr1_lams, e.tr1_p, e.tr1_lamm);
    s.XF(s.ix(N_m1), s.ix(N_a2), s.ix(N_x1), s.ix(N_GND), e.tr1_n);
    s.R(s.ix(N_x1), s.ix(N_b1), e.tr1_rs);
    s.C(s.ix(N_b1), s.ix(N_GND), e.tr1_cs);
    s.C(s.ix(N_b1), s.ix(N_gA), 220e-9);
    s.R(s.ix(N_gA), s.ix(N_N1), 1e6);
    s.R(s.ix(N_N1), s.ix(N_GND), 47000);
    s.R(s.ix(N_N1), s.ix(N_K1), 2200);
    s.R(s.ix(N_Vr), s.ix(N_pA), 47000);
    s.TRI(s.ix(N_pA), s.ix(N_gA), s.ix(N_K1));
    s.C(s.ix(N_pA), s.ix(N_gB), 470e-9);
    s.R(s.ix(N_gB), s.ix(N_GND), 1e6);
    s.TRI(s.ix(N_pB), s.ix(N_gB), s.ix(N_kB));
    s.R(s.ix(N_kB), s.ix(N_GND), 680);
    s.R(s.ix(N_Vr), s.ix(N_pB), 47000);
    s.C(s.ix(N_pB), s.ix(N_M), 1.5e-6);
    s.R(s.ix(N_M), s.ix(N_K1), 47000);
    s.C(s.ix(N_K1), s.ix(N_Z), 10e-6);
    s.R(s.ix(N_Z), s.ix(N_GND), 1e6);
    s.R(s.ix(N_Z), s.ix(N_X), 1000);
    s.R(s.ix(N_X), s.ix(N_Y), 680);
    s.R(s.ix(N_Y), s.ix(N_P2), 1200);
    s.R(s.ix(N_P2), s.ix(N_n8), 2200);
    s.R(s.ix(N_n8), s.ix(N_n7), 4700);
    s.R(s.ix(N_n7), s.ix(N_n6), 12000);
    s.R(s.ix(N_n6), s.ix(N_n5), 100000);
    s.C(s.ix(N_M), s.ix(N_Q5), 470e-9);
    s.R(s.ix(N_Q5), s.ix(N_H), 47000);
    s.R(s.ix(N_H), s.ix(N_GND), 1e6);
    s.R(s.ix(N_H), s.ix(N_GND), e.r_att);
    s.C(s.ix(N_H), s.ix(N_T), e.c8v);
    s.C(s.ix(N_H), s.ix(N_T), e.c9v);
    s.R(s.ix(N_T), s.ix(N_W), e.rtw);
    s.R(s.ix(N_W), s.ix(N_GND), e.rwb);
    s.C(s.ix(N_W), s.ix(N_U), 220e-9);
    s.R(s.ix(N_U), s.ix(N_g2), 1000);
    s.R(s.ix(N_g2), s.ix(N_GND), 1e6);
    s.TRI(s.ix(N_D), s.ix(N_g2), s.ix(N_k2));
    s.R(s.ix(N_k2), s.ix(N_GND), 470);
    s.C(s.ix(N_k2), s.ix(N_GND), 100e-9);
    s.C(s.ix(N_k2), s.ix(N_GND), 470e-6);
    s.R(s.ix(N_D), s.ix(N_O), 1500);
    s.TRI(s.ix(N_HT), s.ix(N_D), s.ix(N_O));
    s.VS(s.ix(N_HT), s.ix(N_GND), e.vht);
    s.R(s.ix(N_HT), s.ix(N_Vr), 1000);
    s.C(s.ix(N_Vr), s.ix(N_GND), 10e-6);
    s.C(s.ix(N_O), s.ix(N_ta), 4.7e-6);
    s.R(s.ix(N_ta), s.ix(N_p2n), e.tr2_rp);
    s.L(s.ix(N_p2n), s.ix(N_m2), e.tr2_llk);
    s.R(s.ix(N_m2), s.ix(N_GND), e.tr2_rc);
    s.C(s.ix(N_m2), s.ix(N_GND), e.tr2_cp);
    s.FL(s.ix(N_m2), s.ix(N_GND), e.tr2_lm, e.tr2_lamk, e.tr2_lams, e.tr2_p, e.tr2_lamm);
    s.XF(s.ix(N_m2), s.ix(N_GND), s.ix(N_x2), s.ix(N_q2), e.tr2_n);
    s.R(s.ix(N_x2), s.ix(N_q1), e.tr2_rs);
    s.R(s.ix(N_q1), s.ix(N_GND), e.rlh);
    s.R(s.ix(N_q2), s.ix(N_GND), e.rlh);
}
} // namespace g9gen
