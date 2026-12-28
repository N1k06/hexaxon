#!/usr/bin/env python3
"""Modello di riferimento di Hexaxon (solo libreria standard).

Implementa docs/MODEL.md nel modo piu' diretto possibile, senza ottimizzazioni.
Verifica le proprieta' del modello e i circuiti d'esempio, poi rigenera
examples/*.hxn e tests/golden/*.json.

    python3 tools/reference_model.py          # verifica e rigenera
    python3 tools/reference_model.py --check  # verifica soltanto
"""
import json, random, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class Circuit:
    def __init__(self):
        self.neurons, self.synapses, self.by_label = [], [], {}

    def n(self, label, x2, r, threshold=1, refractory=0, leak=0, stimulus=()):
        """x2 = 2q + r: colonna in mezzi passi, comoda per disporre i circuiti a mano."""
        assert (x2 - r) % 2 == 0, f"{label}: ({x2},{r}) non e' un punto della griglia"
        assert label not in self.by_label, label
        i = len(self.neurons) + 1
        self.by_label[label] = i
        self.neurons.append(dict(id=i, q=(x2 - r) // 2, r=r, label=label, threshold=threshold,
                                 refractory=refractory, leak=leak, stimulus=sorted(stimulus)))
        return self

    def s(self, a, b, weight=1, delay=1):
        a, b = self.by_label[a], self.by_label[b]
        assert not any((x["from"], x["to"], x["delay"]) == (a, b, delay) for x in self.synapses), (a, b, delay)
        self.synapses.append({"from": a, "to": b, "weight": weight, "delay": delay})
        return self

    def json(self):
        return dict(format="hexaxon", version=1, neurons=self.neurons, synapses=self.synapses)


def simulate(doc, steps, stimulus=None):
    """Restituisce, per ogni passo, (spike, potenziali, refrattarieta') dopo il passo.
    stimulus: {id: tempi}; se presente sostituisce per intero quello del circuito."""
    N = doc["neurons"]
    pos = {n["id"]: k for k, n in enumerate(N)}
    incoming = [[] for _ in N]
    for y in doc["synapses"]:
        incoming[pos[y["to"]]].append((pos[y["from"]], y["weight"], y["delay"]))
    pulses = [set(n["stimulus"] if stimulus is None else stimulus.get(n["id"], ())) for n in N]
    v, rho, S, out = [0] * len(N), [0] * len(N), [], []
    for t in range(steps):
        s = [0] * len(N)
        for i, n in enumerate(N):
            if rho[i] > 0:
                rho[i] -= 1
                continue
            I = sum(w * S[t - d][j] for j, w, d in incoming[i] if t - d >= 0)
            if t in pulses[i]:
                I += n["threshold"]
            u = max(0, max(0, v[i] - n["leak"]) + I)
            if u >= n["threshold"]:
                s[i], v[i], rho[i] = 1, 0, n["refractory"]
            else:
                v[i] = u
        S.append(s)
        out.append((s, v[:], rho[:]))
    return out


def spikes(c, stim, steps, label):
    st = None if stim is None else {c.by_label[k]: t for k, t in stim.items()}
    i = c.by_label[label] - 1
    return [t for t, (s, _, _) in enumerate(simulate(c.json(), steps, st)) if s[i]]


# ---------------------------------------------------------------- circuiti
CELLS = 24

def rule110():
    """Riga di celle: un neurone-cella e un AND a tre ingressi. Una generazione ogni 2 passi."""
    c = Circuit()
    for i in range(CELLS):
        c.n(f"c{i}", 4 * i, 0, stimulus=[0] if i == CELLS - 1 else [])
    for i in range(1, CELLS - 1):
        c.n(f"and{i}", 4 * i, 4, threshold=3, leak=2)
    for i in range(CELLS):
        c.s(f"c{i}", f"c{i}", 1, 2)
        if i + 1 < CELLS:
            c.s(f"c{i+1}", f"c{i}", 1, 2)
        if 0 < i < CELLS - 1:
            for j in (i - 1, i, i + 1):
                c.s(f"c{j}", f"and{i}")
            c.s(f"and{i}", f"c{i}", -2)
    return c

W = 10  # finestra: un treno di spike occupa al massimo 10 passi

def detector(v=5):
    """out emette uno spike se e solo se il treno in ingresso contiene esattamente v spike."""
    c = Circuit()
    c.n("in", 0, 4).n("osc", 4, 4).n("end", 8, 4, threshold=W, refractory=1)
    c.n("ge", 6, 2, threshold=v).n("gt", 6, 6, threshold=v + 1)
    c.n("isGe", 12, 2).n("isGt", 12, 6).n("out", 16, 4, threshold=2, leak=1)
    c.s("in", "osc").s("osc", "osc").s("osc", "end").s("end", "osc", -2)
    c.s("in", "ge").s("in", "gt").s("ge", "isGe").s("gt", "isGt").s("isGe", "isGe").s("isGt", "isGt")
    c.s("isGe", "out").s("isGt", "out", -2).s("end", "out")
    for k in ("ge", "gt", "isGe", "isGt"):
        c.s("end", k, -2 * W)
    return c

def generator(length=3, period=10):
    """Da 'on' in poi emette treni di 'length' spike ogni 'period' passi; 'off' spegne e azzera."""
    c = Circuit()
    c.n("on", 0, 0).n("osc", 4, 0).n("clock", 8, 0, threshold=period).n("stop", 12, 0)
    c.n("out", 12, 4).n("off", 0, 4)
    c.s("on", "osc").s("osc", "osc").s("osc", "clock").s("clock", "out").s("out", "out")
    c.s("clock", "stop", 1, length).s("stop", "out", -1)
    for k in ("osc", "clock", "out"):
        c.s("off", k, -2 * period)
    return c

def memory():
    """Conserva un treno di spike facendolo circolare in un anello di 10 passi (cell -> loop -> cell)."""
    c = Circuit()
    c.n("write", 0, 0).n("first", 4, 0, refractory=W - 1).n("erase", 8, 0).n("eraseEnd", 6, -2)
    c.n("cell", 4, 4).n("loop", 8, 4)
    c.n("read", 0, 8).n("open", 4, 8).n("openEnd", 2, 10).n("out", 8, 8, threshold=2, leak=1)
    c.s("write", "first").s("first", "erase").s("erase", "erase").s("first", "eraseEnd", 1, W)
    c.s("eraseEnd", "erase", -1).s("erase", "loop", -1)
    c.s("write", "cell", 1, 4).s("cell", "loop", 1, W - 1).s("loop", "cell")
    c.s("read", "open").s("open", "open").s("read", "openEnd", 1, W).s("openEnd", "open", -1)
    c.s("open", "out").s("cell", "out")
    return c

RING = ("r1", "r2", "r3", "r4", "r5", "r6")

def ring():
    """Sei neuroni attorno a uno: un treno di al massimo 6 passi circola finche' 'clear' non lo cancella.
    Tutte le sinapsi sono contatti tra neuroni confinanti."""
    c = Circuit()
    c.n("in", -4, 0).n("r1", -2, 0).n("r2", -1, -1).n("r3", 1, -1).n("r4", 2, 0).n("r5", 1, 1).n("r6", -1, 1)
    c.n("clear", 0, 0).n("out", 4, 0)
    c.s("in", "r1").s("r4", "out")
    for a, b in zip(RING, RING[1:] + RING[:1]):
        c.s(a, b).s("clear", a, -1)
    return c

def fsm():
    """Tornello: chiuso --moneta--> aperto --spinta--> chiuso."""
    c = Circuit()
    c.n("coin", 6, 0).n("coinT", 6, 2, threshold=2, leak=1)
    c.n("locked", 0, 4, stimulus=[0]).n("unlocked", 12, 4)
    c.n("pushT", 6, 6, threshold=2, leak=1).n("push", 6, 8)
    c.s("locked", "locked").s("unlocked", "unlocked")
    c.s("coin", "coinT").s("locked", "coinT").s("coinT", "locked", -2).s("coinT", "unlocked")
    c.s("push", "pushT").s("unlocked", "pushT").s("pushT", "unlocked", -2).s("pushT", "locked")
    return c

def comparator():
    """Due treni compatti che partono insieme: il piu' corto esce da min, il piu' lungo da max."""
    c = Circuit()
    c.n("a", 0, 0).n("b", 0, 8).n("aMore", 2, 2).n("bMore", 2, 6).n("swap", 8, 2).n("keep", 8, 6)
    c.n("aMin", 14, 0).n("bMin", 14, 2).n("aMax", 14, 6).n("bMax", 14, 8).n("min", 18, 0).n("max", 18, 8)
    D = W + 2
    c.s("a", "aMore").s("b", "aMore", -1).s("b", "bMore").s("a", "bMore", -1)
    c.s("aMore", "swap").s("bMore", "swap", -1).s("bMore", "keep").s("aMore", "keep", -1)
    c.s("swap", "swap").s("keep", "keep")
    c.s("a", "aMin", 1, D).s("a", "aMax", 1, D).s("b", "bMin", 1, D).s("b", "bMax", 1, D)
    c.s("swap", "aMin", -1).s("swap", "bMax", -1).s("keep", "bMin", -1).s("keep", "aMax", -1)
    c.s("aMin", "min").s("bMin", "min").s("aMax", "max").s("bMax", "max")
    return c


# ---------------------------------------------------------------- verifiche
def random_circuit(rnd, n, parallel=False):
    """parallel: anche piu' sinapsi tra gli stessi due neuroni, con ritardi diversi."""
    c = Circuit()
    for i in range(n):
        th = rnd.randint(1, 6)
        c.n(str(i), 2 * i, 0, th, rnd.randint(0, 4), rnd.choice([0, 0, rnd.randint(0, th - 1)]),
            [t for t in range(50) if rnd.random() < .12])
    for a in range(n):
        for b in range(n):
            if parallel:
                for d in (1, 2, 3, 7):
                    if rnd.random() < .12:
                        c.s(str(a), str(b), rnd.choice([-3, -2, -1, 1, 1, 2, 3]), d)
            elif rnd.random() < .3:
                c.s(str(a), str(b), rnd.choice([-3, -2, -1, 1, 1, 2, 3]), rnd.choice([1, 1, 2, 3, 7]))
    return c

def check_properties(rnd):
    clone = lambda d: json.loads(json.dumps(d))
    raster = lambda d, T=80: [s for s, _, _ in simulate(d, T)]
    for k in range(300):
        doc = random_circuit(rnd, rnd.randint(2, 10), parallel=k % 2 == 1).json()
        N, tr = doc["neurons"], simulate(doc, 80)
        base = [s for s, _, _ in tr]
        last = [None] * len(N)
        for t, (s, v, rho) in enumerate(tr):                                  # P2 limitatezza
            for i, n in enumerate(N):
                assert 0 <= v[i] < n["threshold"] and 0 <= rho[i] <= n["refractory"]
                assert v[i] == 0 or rho[i] == 0
                if s[i]:
                    assert last[i] is None or t - last[i] > n["refractory"]
                    last[i] = t
        d = clone(doc)                                                        # P3 traslazione
        for n in d["neurons"]: n["stimulus"] = [t + 9 for t in n["stimulus"]]
        assert raster(d, 89)[9:] == base
        d = clone(doc); order = list(range(len(N))); rnd.shuffle(order)       # P4 ordine
        d["neurons"] = [d["neurons"][k] for k in order]; rnd.shuffle(d["synapses"])
        assert [[row[order.index(i)] for i in range(len(N))] for row in raster(d)] == base
        d = clone(doc)                                                        # P5 ritardo = catena
        nid = len(N); syn = []
        for y in d["synapses"]:
            prev = y["from"]
            for _ in range(y["delay"] - 1):
                nid += 1
                d["neurons"].append(dict(id=nid, threshold=1, refractory=0, leak=0, stimulus=[]))
                syn.append({"from": prev, "to": nid, "weight": 1, "delay": 1}); prev = nid
            syn.append({"from": prev, "to": y["to"], "weight": y["weight"], "delay": 1})
        d["synapses"] = syn
        assert [row[:len(N)] for row in raster(d)] == base
        d = clone(doc); f = rnd.randint(2, 5)                                 # P6 scala
        d["neurons"][0]["threshold"] *= f; d["neurons"][0]["leak"] *= f
        for y in d["synapses"]:
            if y["to"] == N[0]["id"]: y["weight"] *= f
        assert raster(d) == base
        a, b = clone(doc), clone(doc)                                         # P7 perdita massima
        for n in a["neurons"]: n["leak"] = n["threshold"] - 1
        for n in b["neurons"]: n["leak"] = 10 ** 6
        ta = simulate(a, 80)
        assert [x[0] for x in ta] == raster(b)
        pos = {n["id"]: j for j, n in enumerate(N)}
        for t, (s, _, _) in enumerate(ta):                                    # ... = porta a soglia
            for i, n in enumerate(a["neurons"]):
                if n["refractory"]: continue
                I = sum(y["weight"] * ta[t - y["delay"]][0][pos[y["from"]]] for y in a["synapses"]
                        if y["to"] == n["id"] and t >= y["delay"]) + n["threshold"] * (t in n["stimulus"])
                assert s[i] == (I >= n["threshold"])
        d = clone(doc)                                                        # P8 quiete
        for n in d["neurons"]: n["stimulus"] = []
        assert not any(map(any, raster(d)))

def check_circuits(rnd):
    # Rule 110 contro il calcolo diretto
    c = rule110(); G = 60; tr = simulate(c.json(), 2 * G)
    row = [0] * (CELLS - 1) + [1]
    for g in range(G):
        assert tr[2 * g][0][:CELLS] == row, g
        assert not any(tr[2 * g + 1][0][:CELLS])
        p = [0] + row + [0]
        row = [(110 >> (4 * p[i] + 2 * p[i + 1] + p[i + 2])) & 1 for i in range(CELLS)]
    trains = lambda m: [set(range(m))] + [{0} | set(rnd.sample(range(1, W), m - 1)) for _ in range(8)]
    # Rivelatore: ogni soglia, ogni conteggio, due treni di fila
    for v in range(1, W + 1):
        c = detector(v)
        for m1 in range(1, W + 1):
            for a in trains(m1):
                m2 = rnd.randint(1, W); b = rnd.choice(trains(m2)); gap = GAP_DET
                got = spikes(c, {"in": a | {t + gap for t in b}}, 60, "out")
                assert got == [W + 2] * (m1 == v) + [W + 2 + gap] * (m2 == v), (v, sorted(a), sorted(b), got)
    # Generatore: lunghezze, periodi, spegnimento e riaccensione
    for period in range(1, 13):
        for length in range(1, period + 1):
            c = generator(length, period); s0 = period + 2
            got = spikes(c, {"on": {0}}, 60, "out")
            assert got == [t for t in range(s0, 60) if (t - s0) % period < length], (length, period, got)
            off = rnd.randint(20, 40); on = off + length + 2
            got = [t for t in spikes(c, {"on": {0, on}, "off": {off}}, 130, "out") if t > off]
            assert got == [t for t in range(on + s0, 130) if (t - on - s0) % period < length], (length, period)
    # Memoria: scrittura, riscrittura, lettura in ogni fase
    c = memory()
    for m1 in range(1, W + 1):
        for m2 in range(1, W + 1):
            r1, r2 = 20 + rnd.randrange(W), 75 + rnd.randrange(W); w2 = 45 + rnd.randrange(W)
            a, b = rnd.choice(trains(m1)), rnd.choice(trains(m2))
            got = spikes(c, {"write": a | {w2 + t for t in b}, "read": {r1, r2}}, 110, "out")
            assert (sum(t < w2 for t in got), sum(t >= w2 for t in got)) == (m1, m2), (m1, m2, got)
    # Anello: ogni treno possibile di 6 passi, poi cancellazione in ogni fase
    c = ring()
    assert all(abs(P[0]) + abs(P[1]) + abs(P[0] + P[1]) == 2 for y in c.synapses
               for A, B in [(c.neurons[y["from"] - 1], c.neurons[y["to"] - 1])]
               for P in [(B["q"] - A["q"], B["r"] - A["r"])])
    for bits in range(1, 64):
        a = {t for t in range(6) if bits >> t & 1}
        for clear in range(24, 30):
            got = spikes(c, {"in": a, "clear": {clear}}, 60, "out")
            assert got == [t for t in range(5, clear + 2) if (t - 5) % 6 in a], (a, clear, got)
    # Macchina a stati: sequenze casuali di eventi a distanza minima 2
    c = fsm()
    for _ in range(200):
        t, st, ev, want = 3, "locked", {"locked": {0}, "coin": set(), "push": set()}, []
        while t < 60:
            e = rnd.choice(["coin", "push"]); ev[e].add(t)
            st = {"coin": "unlocked", "push": "locked"}[e]
            want.append((t + 2, st)); t += rnd.randint(2, 5)
        L, U = spikes(c, ev, 70, "locked"), spikes(c, ev, 70, "unlocked")
        for t, st in want:
            assert (t in L, t in U) == (st == "locked", st == "unlocked"), (ev, t)
    # Comparatore: ogni coppia, due confronti di fila
    c = comparator()
    for a in range(W + 1):
        for b in range(W + 1):
            a2, b2 = rnd.randint(0, W), rnd.randint(0, W); g = GAP_CMP
            st = {"a": set(range(a)) | {g + t for t in range(a2)}, "b": set(range(b)) | {g + t for t in range(b2)}}
            lo, hi = spikes(c, st, 90, "min"), spikes(c, st, 90, "max"); f = lambda x: [W + 3 + t for t in range(x)]
            assert lo == f(min(a, b)) + [g + t for t in f(min(a2, b2))], (a, b, a2, b2, lo)
            assert hi == f(max(a, b)) + [g + t for t in f(max(a2, b2))], (a, b, a2, b2, hi)

GAP_DET, GAP_CMP = 12, 22  # distanza minima fra l'inizio di due treni consecutivi


# ---------------------------------------------------------------- file generati
EXAMPLES = {"rule110": rule110, "detector": detector, "generator": generator,
            "memory": memory, "ring": ring, "fsm": fsm, "comparator": comparator}
DEMO = {"rule110": {}, "detector": {"in": [0, 1, 3, 4, 8, 20, 21, 22]}, "generator": {"on": [0], "off": [45]},
        "memory": {"write": [0, 1, 2, 5], "read": [20, 40]}, "ring": {"in": [0, 1, 3], "clear": [40]}, "fsm": {"coin": [6, 25], "push": [15, 35]},
        "comparator": {"a": [0, 1, 2, 3, 4], "b": [0, 1]}}

def dump(path, doc):
    def rows(k): return ",\n".join("    " + json.dumps(x, ensure_ascii=False) for x in doc[k])
    head = "".join(f'  "{k}": {json.dumps(v)},\n' for k, v in doc.items() if k not in ("neurons", "synapses", "trace"))
    keys = [k for k in ("neurons", "synapses", "trace") if k in doc]
    path.write_text("{\n" + head + ",\n".join(f'  "{k}": [\n{rows(k)}\n  ]' for k in keys) + "\n}\n")

def trace(doc, steps):
    ids = [n["id"] for n in doc["neurons"]]
    return [dict(t=t, spikes=[i for i, x in zip(ids, s) if x], potential=v, refractory=r)
            for t, (s, v, r) in enumerate(simulate(doc, steps))]

def generate():
    for name, make in EXAMPLES.items():
        c = make()
        for k, ts in DEMO[name].items(): c.neurons[c.by_label[k] - 1]["stimulus"] = ts
        doc = c.json(); dump(ROOT / f"examples/{name}.hxn", doc)
        dump(ROOT / f"tests/golden/{name}.json", dict(circuit=f"examples/{name}.hxn", trace=trace(doc, 64)))
    rnd = random.Random(110)
    for k in range(8):
        doc = random_circuit(rnd, 6 + 2 * k).json(); dump(ROOT / f"tests/golden/random-{k}.hxn", doc)
        dump(ROOT / f"tests/golden/random-{k}.json", dict(circuit=f"tests/golden/random-{k}.hxn", trace=trace(doc, 64)))
    rnd = random.Random(111)
    for k in range(4):
        doc = random_circuit(rnd, 6 + 4 * k, parallel=True).json(); dump(ROOT / f"tests/golden/parallel-{k}.hxn", doc)
        dump(ROOT / f"tests/golden/parallel-{k}.json", dict(circuit=f"tests/golden/parallel-{k}.hxn", trace=trace(doc, 64)))

if __name__ == "__main__":
    check_properties(random.Random(1)); print("proprieta' del modello: ok")
    check_circuits(random.Random(2)); print("circuiti d'esempio: ok")
    if "--check" not in sys.argv:
        generate(); print("examples/ e tests/golden/ rigenerati")
