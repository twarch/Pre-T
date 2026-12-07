"""Genere Source/G9Gen.h (netlist, tables, graines DC, filtre demi-bande) a partir de g9model.py"""
import os, re, sys
import numpy as np
from scipy.signal import firwin
sys.path.insert(0, os.path.dirname(__file__))
import g9model as g

NODE_ORDER = list(g.NODES) + ['a1', 'a2']
ENV_NAMES = ['rsh', 'rlh', 'r_att', 'c8v', 'c9v', 'rtw', 'rwb', 'vht'] + \
            ['tr1_' + k for k in ('rp', 'llk', 'rc', 'rs', 'cs', 'n', 'lamk', 'lams', 'lm', 'p', 'lamm')] + \
            ['tr2_' + k for k in ('rp', 'llk', 'rc', 'rs', 'cp', 'n', 'lamk', 'lams', 'lm', 'p', 'lamm')]


def expr(s):
    return re.sub(r'(?<![\w.])([A-Za-z_]\w*)', lambda m: ('e.' + m.group(1)) if m.group(1) in ENV_NAMES else m.group(1), s)


def lit(v):
    return repr(float(v))


def netlist_cpp():
    out = []
    for typ, a in g.parse():
        nd = lambda x: "s.ix(N_%s)" % x
        if typ in ('R', 'C', 'L'):
            out.append("    s.%s(%s, %s, %s);" % (typ, nd(a[0]), nd(a[1]), expr(a[2])))
        elif typ == 'FL':
            out.append("    s.FL(%s, %s, %s, %s, %s, %s, %s);" % (nd(a[0]), nd(a[1]), expr(a[2]), expr(a[3]), expr(a[4]), expr(a[5]), expr(a[6])))
        elif typ == 'XF':
            out.append("    s.XF(%s, %s, %s, %s, %s);" % (nd(a[0]), nd(a[1]), nd(a[2]), nd(a[3]), expr(a[4])))
        elif typ == 'VS':
            out.append("    s.VS(%s, %s, %s);" % (nd(a[0]), nd(a[1]), expr(a[2])))
        elif typ == 'TRI':
            out.append("    s.TRI(%s, %s, %s);" % (nd(a[0]), nd(a[1]), nd(a[2])))
    return "\n".join(out)


net_txt = g.emit_stamps()
NC = len(re.findall(r'stC\(', net_txt)); NLI = len(re.findall(r'stL\(', net_txt))
NF = len(re.findall(r'stFL\(', net_txt)); NT = len(re.findall(r'stTRI\(', net_txt))

L = []
A = L.append
A("// GENERE par tools/gen_cpp.py a partir de tools/g9model.py. Ne pas editer a la main.")
A("#pragma once")
A("namespace g9gen {")
A("enum Node { " + ", ".join("N_%s" % n for n in NODE_ORDER) + ", NODECOUNT };")
A("constexpr int NC = %d, NLI = %d, NF = %d, NT = %d;" % (NC, NLI, NF, NT))
A("struct Env { double " + ", ".join("%s = 0" % n for n in ENV_NAMES) + "; };")
A("struct TrTable { double rp, llk, rc, rs, cx, n, lamk, lams, lm, p, lamm; };")
A("// cx = cs (TR1) ou cp (TR2)")
for nm, tab, cx in (('TR1', g.TR1, 'cs'), ('TR2', g.TR2, 'cp')):
    A("inline const TrTable %s[%d] = {" % (nm, len(tab)))
    for k in sorted(tab):
        d = tab[k]
        A("    { %s }," % ", ".join(lit(d[x]) for x in ('rp', 'llk', 'rc', 'rs', cx, 'n', 'lamk', 'lams', 'lm', 'p', 'lamm')))
    A("};")
A("constexpr int SW_COUNT = %d;" % len(g.SWITCH_NODES))
A("inline const int SW_POS[SW_COUNT] = { " + ", ".join(str(p) for p in g.SWITCH_NODES) + " };")
A("inline const int SW_NODE[SW_COUNT] = { " + ", ".join("N_%s" % n for n in g.SWITCH_NODES.values()) + " };")
A("inline const double ATT_R[5] = { 0, 5600.0, 10000.0, 22000.0, 82000.0 };")
h = firwin(63, 0.5, window=('kaiser', 8.0)); h = h / h.sum()
A("inline const double HB[63] = { " + ", ".join("%.12e" % v for v in h) + " };")
net = g.Net(dict(mode=0, gpos=1, hpf=0, pot=5.0)); net.dc()
A("// graines DC (mode Mic, gain 1, pot 5)")
A("inline const double SEED[NODECOUNT] = { " + ", ".join(("%.6f" % net.v[net.idx[n]]) if (n in net.idx and net.idx[n] >= 0) else "0.0" for n in NODE_ORDER) + " };")
A("template <class S> void netlist(S& s, const Env& e) {")
A(netlist_cpp())
A("}")
A("} // namespace g9gen")
out = "\n".join(L) + "\n"
dst = os.path.join(os.path.dirname(__file__), '..', 'Source', 'G9Gen.h')
open(dst, 'w').write(out)
print("ok", NC, NLI, NF, NT, len(out))
