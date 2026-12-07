"""
Gyratec IX (G9) : netlist d'un canal, solveur DC (Newton) et analyse AC (petits signaux).
Le meme netlist (NETLIST) sert a generer le code de stamping du JSFX.
Les expressions de valeurs n'utilisent que + - * / ( ) et des variables, valables en Python et en EEL2.
"""
import math, re
import numpy as np

# ----------------------------------------------------------------------------------------------
# Netlist (un canal). Syntaxe : TYPE noeuds... valeur(s)
#   R n1 n2 val | C n1 n2 val | L n1 n2 val | FL n1 n2 L0 lamk lams p lamm | XF np nm sp sm n
#   TRI P G K   | VS n+ n- val
# ----------------------------------------------------------------------------------------------
NETLIST = """
# --- source (Norton) et reseau d'entree micro/ligne
R pinP GND rsh
R pinM GND rsh
R pinP GND 6800
R pinM GND 6800
R pinP A 4700
R pinM B 4700
R A B 470
# --- TR1 (transfo d'entree)
R a1 p1 tr1_rp
L p1 m1 tr1_llk
R m1 a2 tr1_rc
FL m1 a2 tr1_lm tr1_lamk tr1_lams tr1_p tr1_lamm
XF m1 a2 x1 GND tr1_n
R x1 b1 tr1_rs
C b1 GND tr1_cs
# --- V1A
C b1 gA 220e-9
R gA N1 1e6
R N1 GND 47000
R N1 K1 2200
R Vr pA 47000
TRI pA gA K1
# --- V1B
C pA gB 470e-9
R gB GND 1e6
TRI pB gB kB
R kB GND 680
R Vr pB 47000
# --- sortie V1B, contre-reaction, reseau de gain
C pB M 1.5e-6
R M K1 47000
C K1 Z 10e-6
R Z GND 1e6
R Z X 1000
R X Y 680
R Y P2 1200
R P2 n8 2200
R n8 n7 4700
R n7 n6 12000
R n6 n5 100000
C M Q5 470e-9
R Q5 H 47000
R H GND 1e6
R H GND r_att
C H T c8v
C H T c9v
R T W rtw
R W GND rwb
# --- etage de sortie V2 (SRPP)
C W U 220e-9
R U g2 1000
R g2 GND 1e6
TRI D g2 k2
R k2 GND 470
C k2 GND 100e-9
C k2 GND 470e-6
R D O 1500
TRI HT D O
VS HT GND vht
R HT Vr 1000
C Vr GND 10e-6
# --- TR2 (transfo de sortie)
C O ta 4.7e-6
R ta p2n tr2_rp
L p2n m2 tr2_llk
R m2 GND tr2_rc
C m2 GND tr2_cp
FL m2 GND tr2_lm tr2_lamk tr2_lams tr2_p tr2_lamm
XF m2 GND x2 q2 tr2_n
R x2 q1 tr2_rs
R q1 GND rlh
R q2 GND rlh
"""

NODES = ("GND pinP pinM A B p1 m1 x1 b1 gA N1 K1 pA gB kB pB M Q5 Z X Y P2 n8 n7 n6 n5 Vr HT "
         "H T W U g2 k2 D O ta p2n m2 x2 q1 q2").split()

TRIODE = dict(mu=21.5, kp=84.0, kvb=300.0, kg1=1180.0, ex=1.3,   # Koren, 12AU7 / ECC82
              gg=6.06e-4, cg=9.01, xi=1.358,                       # courant de grille (Dempwolf, 12AX7, a calibrer)
              cgk=0.0, cgp=0.0, cpk=0.0)

SWITCH_NODES = {11: 'X', 10: 'Y', 9: 'P2', 8: 'n8', 7: 'n7', 6: 'n6', 5: 'n5'}   # noeud mis a la masse par SW2
ATT_R = {1: 5600.0, 2: 10000.0, 3: 22000.0, 4: 82000.0}

# Transfos : (nom, valeurs). lamk/lams = flux (Wb) ou l'inductance commence a chuter (cubique / dure)
RATED = 5.8e-3   # Wb : flux nominal d'une paire d'enroulements OEP A262 en serie (100 mW @ 300 Hz = 1 mW @ 30 Hz)
TR1 = {
    0: dict(name="OEP A262A3E (serie/serie 1:6,45)", rp=20.6, llk=2.5e-3, lm=4.1556, rc=50e3, rs=1143.0, cs=120e-12, n=6.45,
            lamk=2 * RATED, lams=3 * RATED, p=3.1061, lamm=1.4956e-04),
    1: dict(name="Lundahl LL1528 (1:5, estimation)", rp=21.0, llk=1.0e-3, lm=24.934, rc=100e3, rs=900.0, cs=60e-12, n=5.0,
            lamk=22e-3, lams=30e-3, p=3.1061, lamm=2.8365e-04),
}
TR2 = {
    0: dict(name="OEP A262A2E (2+2 serie -> 1+1 serie)", rp=119.0, llk=8e-3, lm=9.495, rc=100e3, rs=20.6, cp=200e-12, n=0.5,
            lamk=4 * RATED, lams=6 * RATED, p=15.1262, lamm=1.6191e-04),
    1: dict(name="Lundahl LL5402 (2:1, estimation)", rp=60.0, llk=0.8e-3, lm=56.967, rc=200e3, rs=14.0, cp=150e-12, n=0.5,
            lamk=20e-3, lams=60e-3, p=15.1262, lamm=1.3958e-04),
}

DEFAULT_CFG = dict(mode=1, gpos=11, hpf=0, pot=10.0, tr1=0, tr2=0, rs=100.0, rload=10e3, vht=245.0,
                   l1scale=1.0, l2scale=1.0)


def derive(cfg):
    """Variables derivees (miroir exact du bloc 'derive' du JSFX)."""
    e = {}
    e['rsh'] = cfg['rs'] / 2.0
    t1 = TR1[cfg['tr1']]
    e['tr1_rp'], e['tr1_llk'], e['tr1_rc'], e['tr1_rs'], e['tr1_cs'], e['tr1_n'] = (
        t1['rp'], t1['llk'], t1['rc'], t1['rs'], t1['cs'], t1['n'])
    e['tr1_lm'] = t1['lm'] * cfg['l1scale']
    e['tr1_lamk'], e['tr1_lams'] = t1['lamk'], t1['lams']
    e['tr1_p'], e['tr1_lamm'] = t1['p'], t1['lamm']
    t2 = TR2[cfg['tr2']]
    e['tr2_rp'], e['tr2_llk'], e['tr2_rc'], e['tr2_rs'], e['tr2_cp'], e['tr2_n'] = (
        t2['rp'], t2['llk'], t2['rc'], t2['rs'], t2['cp'], t2['n'])
    e['tr2_lm'] = t2['lm'] * cfg['l2scale']
    e['tr2_lamk'], e['tr2_lams'] = t2['lamk'], t2['lams']
    e['tr2_p'], e['tr2_lamm'] = t2['p'], t2['lamm']
    e['rlh'] = cfg['rload'] / 2.0
    g = cfg['gpos']
    e['r_att'] = ATT_R[g] if g <= 4 else 1e12
    e['c8v'] = 10e-9 if cfg['hpf'] == 1 else 0.0
    e['c9v'] = 22e-9 if cfg['hpf'] == 2 else 0.0
    x = (cfg['pot'] / 10.0) ** 2.74
    x = min(max(x, 1e-4), 1 - 1e-4)
    e['rtw'] = 47e3 * (1 - x)
    e['rwb'] = 47e3 * x
    e['vht'] = cfg['vht']
    return e


def aliases(cfg):
    """Fusions de noeuds (commutateurs idéaux)."""
    al = {}
    al['a1'] = 'A' if cfg['mode'] == 1 else 'pinP'
    al['a2'] = 'B' if cfg['mode'] == 1 else 'pinM'
    g = cfg['gpos']
    if g >= 5:
        al[SWITCH_NODES[g]] = 'GND'
    al['T'] = 'H' if cfg['hpf'] == 0 else 'T'
    return al


def parse():
    els = []
    for line in NETLIST.splitlines():
        line = line.split('#')[0].strip()
        if not line:
            continue
        tok = line.split()
        els.append((tok[0], tok[1:]))
    return els


# ----------------------------------------------------------------------------------------------
def koren(vgk, vpk, t=TRIODE):
    """Courant plaque/grille et derivees : Ip, dIp/dvgk, dIp/dvpk, Ig, dIg/dvgk"""
    mu, kp, kvb, kg1, ex = t['mu'], t['kp'], t['kvb'], t['kg1'], t['ex']
    s = math.sqrt(kvb + vpk * vpk)
    u = kp * (1.0 / mu + vgk / s)
    S = u if u > 30 else math.log1p(math.exp(u))
    sg = 1.0 / (1.0 + math.exp(-u)) if u > -700 else 0.0
    E1 = vpk / kp * S
    if E1 > 0:
        Ip = 2.0 / kg1 * E1 ** ex
        dE_g = vpk * sg / s
        dE_p = S / kp - vpk * vpk * sg * vgk / s ** 3
        dI = 2.0 * ex / kg1 * E1 ** (ex - 1.0)
        dIg_, dIp_ = dI * dE_g, dI * dE_p
    else:
        Ip, dIg_, dIp_ = 0.0, 0.0, 0.0
    ug = t['cg'] * vgk
    Sg = ug if ug > 30 else math.log1p(math.exp(ug))
    sgg = 1.0 / (1.0 + math.exp(-ug)) if ug > -700 else 0.0
    base = Sg / t['cg']
    Ig = t['gg'] * base ** t['xi'] if base > 0 else 0.0
    dIg = t['gg'] * t['xi'] * base ** (t['xi'] - 1.0) * sgg if base > 0 else 0.0
    return Ip, dIg_, dIp_, Ig, dIg


class Net:
    def __init__(self, cfg=None, tri=TRIODE):
        self.cfg = dict(DEFAULT_CFG)
        if cfg:
            self.cfg.update(cfg)
        self.tri = tri
        self.env = derive(self.cfg)
        al = aliases(self.cfg)
        def res(n):
            while n in al and al[n] != n:
                n = al[n]
            return n
        self.res = res
        used = [n for n in NODES if n != 'GND' and res(n) == n]
        self.idx = {n: i for i, n in enumerate(used)}
        self.idx['GND'] = -1
        self.N = len(used)
        self.els = []
        self.nx = 0   # inconnues supplementaires
        for typ, a in parse():
            if typ in ('R', 'C', 'L'):
                n1, n2, v = a
                self.els.append((typ, self.ix(n1), self.ix(n2), self.val(v)))
            elif typ == 'FL':
                n1, n2, l0, lk, ls, pp, lm_ = a
                # inductance de petit signal = L0/(1+p) (faible flux)
                self.els.append(('FL', self.ix(n1), self.ix(n2), self.val(l0) / (1.0 + self.val(pp)), self.val(lk), self.val(ls)))
            elif typ == 'XF':
                self.els.append(('XF', self.ix(a[0]), self.ix(a[1]), self.ix(a[2]), self.ix(a[3]), self.val(a[4]), self.nx))
                self.nx += 1
            elif typ == 'VS':
                self.els.append(('VS', self.ix(a[0]), self.ix(a[1]), self.val(a[2]), self.nx))
                self.nx += 1
            elif typ == 'TRI':
                P, G, K = [self.ix(x) for x in a]
                self.els.append(('TRI', P, G, K))
        self.n = self.N + self.nx
        self.v = None

    def ix(self, n):
        return self.idx[self.res(n)]

    def val(self, s):
        try:
            return float(s)
        except ValueError:
            return float(self.env[s])

    # -- stamps
    @staticmethod
    def _g(A, a, b, g):
        if a >= 0: A[a, a] += g
        if b >= 0: A[b, b] += g
        if a >= 0 and b >= 0:
            A[a, b] -= g; A[b, a] -= g

    def _xf(self, A, e, row0):
        _, npn, nmn, sp, sm, n, k = e
        j = self.N + k
        for node, c in ((npn, 1.0), (nmn, -1.0), (sp, -1.0 / n), (sm, 1.0 / n)):
            if node >= 0: A[node, j] += c
        for node, c in ((sp, 1.0), (sm, -1.0), (npn, -n), (nmn, n)):
            if node >= 0: A[j, node] += c

    def _vs(self, A, e):
        _, a, b, v, k = e
        j = self.N + k
        if a >= 0: A[a, j] += 1.0; A[j, a] += 1.0
        if b >= 0: A[b, j] -= 1.0; A[j, b] -= 1.0

    # -- DC
    def dc(self, iters=200, verbose=False):
        n = self.n
        N = self.N
        Alin = np.zeros((n, n), dtype=float)
        rhs0 = np.zeros(n)
        for e in self.els:
            t = e[0]
            if t == 'R':
                self._g(Alin, e[1], e[2], 1.0 / e[3])
            elif t in ('L', 'FL'):
                self._g(Alin, e[1], e[2], 1e3)
            elif t == 'XF':
                self._xf(Alin, e, 0)
            elif t == 'VS':
                self._vs(Alin, e)
                rhs0[N + e[4]] = e[3]
        tris = [e for e in self.els if e[0] == 'TRI']
        y = np.zeros(n)
        y[self.ix('HT')] = self.cfg['vht']
        for it in range(iters):
            A = Alin.copy()
            rhs = rhs0.copy()
            for (_, P, G, K) in tris:
                vp, vg, vk = (y[P] if P >= 0 else 0.0), (y[G] if G >= 0 else 0.0), (y[K] if K >= 0 else 0.0)
                vgk, vpk = vg - vk, vp - vk
                Ip, gm, gp, Ig, gg = koren(vgk, vpk, self.tri)
                # Ip circule P -> K ; Ig circule G -> K
                for (a, b, g, ctrl_a, ctrl_b, i0, vc) in (
                        (P, K, gm, G, K, Ip, vgk), (P, K, gp, P, K, 0.0, vpk), (G, K, gg, G, K, Ig, vgk)):
                    pass
                # linearisation : i = i0 + gm (vgk - vgk0) + gp (vpk - vpk0)
                def add(row, col, val):
                    if row >= 0 and col >= 0: A[row, col] += val
                for row, sgn in ((P, 1.0), (K, -1.0)):
                    for col, c in ((G, gm), (K, -gm - gp), (P, gp)):
                        add(row, col, sgn * c)
                    if row >= 0: rhs[row] -= sgn * (Ip - gm * vgk - gp * vpk)
                for row, sgn in ((G, 1.0), (K, -1.0)):
                    for col, c in ((G, gg), (K, -gg)):
                        add(row, col, sgn * c)
                    if row >= 0: rhs[row] -= sgn * (Ig - gg * vgk)
            ynew = np.linalg.solve(A, rhs)
            d = ynew - y
            m = np.max(np.abs(d[:N]))
            lim = 15.0
            if m > lim:
                d *= lim / m
            y = y + d
            if np.max(np.abs(d)) < 1e-9:
                break
        self.v = y
        self.iters = it + 1
        return y

    def vn(self, name):
        i = self.ix(name)
        return 0.0 if i < 0 else self.v[i]

    # -- AC
    def ac(self, f, vin=1.0):
        w = 2 * math.pi * f
        s = 1j * w
        n, N = self.n, self.N
        A = np.zeros((n, n), dtype=complex)
        rhs = np.zeros(n, dtype=complex)
        for e in self.els:
            t = e[0]
            if t == 'R':
                self._g(A, e[1], e[2], 1.0 / e[3])
            elif t == 'C':
                self._g(A, e[1], e[2], s * e[3])
            elif t == 'L':
                self._g(A, e[1], e[2], 1.0 / (s * e[3]))
            elif t == 'FL':
                self._g(A, e[1], e[2], 1.0 / (s * e[3]))
            elif t == 'XF':
                self._xf(A, e, 0)
            elif t == 'VS':
                self._vs(A, e)
            elif t == 'TRI':
                _, P, G, K = e
                vp, vg, vk = [(self.v[x] if x >= 0 else 0.0) for x in (P, G, K)]
                Ip, gm, gp, Ig, gg = koren(vg - vk, vp - vk, self.tri)
                def add(row, col, val):
                    if row >= 0 and col >= 0: A[row, col] += val
                for row, sgn in ((P, 1.0), (K, -1.0)):
                    for col, c in ((G, gm), (K, -gm - gp), (P, gp)):
                        add(row, col, sgn * c)
                for row, sgn in ((G, 1.0), (K, -1.0)):
                    for col, c in ((G, gg), (K, -gg)):
                        add(row, col, sgn * c)
                t_ = self.tri
                for (a, b, c) in ((G, K, t_['cgk']), (G, P, t_['cgp']), (P, K, t_['cpk'])):
                    self._g(A, a, b, s * c)
        i_in = vin / self.cfg['rs']
        rhs[self.ix('pinP')] += i_in
        rhs[self.ix('pinM')] -= i_in
        y = np.linalg.solve(A, rhs)
        return y

    def gain_db(self, f, vin=1.0):
        y = self.ac(f, vin)
        vo = y[self.ix('q1')] - y[self.ix('q2')]
        return 20 * math.log10(abs(vo) / vin + 1e-30), math.degrees(np.angle(vo))


# ----------------------------------------------------------------------------------------------
def emit_stamps():
    """Genere le code EEL2 des appels de stamping (meme ordre que le netlist)."""
    out = []
    for typ, a in parse():
        def nd(x):
            return "ix(N_%s)" % x
        if typ in ('R', 'C', 'L'):
            fn = {'R': 'stR', 'C': 'stC', 'L': 'stL'}[typ]
            out.append("%s(%s,%s,%s);" % (fn, nd(a[0]), nd(a[1]), a[2]))
        elif typ == 'FL':
            out.append("stFL(%s,%s,%s,%s,%s,%s,%s);" % (nd(a[0]), nd(a[1]), a[2], a[3], a[4], a[5], a[6]))
        elif typ == 'XF':
            out.append("stXF(%s,%s,%s,%s,%s);" % (nd(a[0]), nd(a[1]), nd(a[2]), nd(a[3]), a[4]))
        elif typ == 'VS':
            out.append("stVS(%s,%s,%s);" % (nd(a[0]), nd(a[1]), a[2]))
        elif typ == 'TRI':
            out.append("stTRI(%s,%s,%s);" % (nd(a[0]), nd(a[1]), nd(a[2])))
    return "\n".join(out)


if __name__ == "__main__":
    net = Net()
    net.dc()
    print("DC iterations:", net.iters, "n =", net.n)
    for nm in ['HT', 'Vr', 'pA', 'K1', 'N1', 'gA', 'pB', 'kB', 'M', 'D', 'O', 'k2', 'Q5', 'Z', 'H']:
        print("%4s %8.3f V" % (nm, net.vn(nm)))
