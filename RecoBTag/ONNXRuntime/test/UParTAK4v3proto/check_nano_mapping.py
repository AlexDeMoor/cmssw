#!/usr/bin/env python3
"""End-to-end check of the nano wiring: every Jet_btagUParT_v3proto_AK4* branch against the producer score it must
carry, for the same jets (nano jets joined to a v3proto input+score dump on event, eta, phi).

    python3 -I check_nano_mapping.py nano.root dump_with_scores.root [summary.json]

Tolerance: the nano mantissa precision (12 bits for taggers, 10 for regression) -> relative 2^-(precision-1).
"""
import json
import re
import sys

import numpy as np
import uproot

nano_path, dump_path = sys.argv[1], sys.argv[2]
out = sys.argv[3] if len(sys.argv) > 3 else None
P = "Jet_btagUParT_v3proto_AK4"
# exact nano-name -> JetTag-instance map for the charge classes, from the generated model spec
import importlib.util
import os

_spec = importlib.util.spec_from_file_location(
    "spec", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../python/UParTAK4v3protoModelSpec.py"))
_m = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_m)
CHARGE_MAP = {c.rstrip("_").replace("_charge", ""): _m.chargeInstance(c) for c in _m.CHARGE_CLASSES}
assert len(CHARGE_MAP) == len(_m.CHARGE_CLASSES)
ev = uproot.open(nano_path)["Events"]
nk = [k for k in ev.keys() if k.startswith(P)]
na = ev.arrays(nk + ["event", "Jet_eta", "Jet_phi"], library="np")
dt = uproot.open(dump_path)["v3protoDump/tree"]
dk = [k for k in dt.keys() if k.startswith("score_")]
da = dt.arrays(dk + ["event", "jet_input_eta", "jet_input_phi", "is_filled"], library="np")


def expected(name, i):
    s = lambda x: float(da["score_" + x][i])
    short = name[len(P):]
    table = {"B": "BvsAll", "BvsL": "BvsL", "BvsC": "BvsC", "CvL": "CvsL", "CvB": "CvsB", "QvG": "QvsG",
             "TauVJet": "TauVsJet", "TauVEle": "TauVsEle", "TauVMu": "TauVsMu", "BvsAll_kc0p05": "BvsAllkc0p05",
             "RegPtRawCorr": "ptcorr", "TauPi0": "taupi0"}
    if short in table:
        return s(table[short]), (10 if short in ("RegPtRawCorr", "TauPi0") else 12)
    if short == "RegPtRawRes":
        return 0.5 * (s("ptreshigh") - s("ptreslow")), 10
    if short.startswith("prob"):
        return s(short), 12
    if short.startswith(("ChargeB_", "ChargeC_")):
        Q = short[6]
        cls = {k: "chargeIs" + v for k, v in (("plus", Q + "plus"), ("minus", Q + "minus"), ("neu", Q + "0"),
                                                ("neubar", Q + "0bar"), ("pp2", Q + Q + "plus2"),
                                                ("mm2", Q + Q + "minus2"), ("neu2", Q + Q + "0"))}
        g = {k: s(v) for k, v in cls.items()}
        what = short[8:]

        def r(num, den):
            d = sum(g[x] for x in den)
            return sum(g[x] for x in num) / d if d > 0 else -1.0

        if what == "sum":
            return sum(g.values()), 12
        if what == Q + "plusVs" + Q + "minus":
            return r(["plus"], ["plus", "minus"]), 12
        if what == Q + "0Vs" + Q + "0bar":
            return r(["neu"], ["neu", "neubar"]), 12
        if what == Q + Q + "plus2Vs" + Q + Q + "minus2":
            return r(["pp2"], ["pp2", "mm2"]), 12
        if what == "posVsNeg":
            return r(["plus", "pp2"], ["plus", "pp2", "minus", "mm2"]), 12
        raise SystemExit(f"unmapped derived charge variable {name}")
    if short.startswith("Charge_"):
        inst = CHARGE_MAP[short[len("Charge_"):]]
        return s(inst), 12
    raise SystemExit(f"unmapped nano branch {name}")


idx = {}
for i, (e, eta, phi) in enumerate(zip(da["event"], da["jet_input_eta"], da["jet_input_phi"])):
    idx.setdefault(int(e), []).append((i, float(eta), float(phi)))

worst = {k: 0.0 for k in nk}
n_jets = 0
for ie, e in enumerate(na["event"]):
    for j, (eta, phi) in enumerate(zip(na["Jet_eta"][ie], na["Jet_phi"][ie])):
        c = [x for x in idx.get(int(e), []) if abs(x[1] - eta) < 2e-3 and abs(np.remainder(x[2] - phi + np.pi, 2 * np.pi) - np.pi) < 2e-3]
        if len(c) != 1:
            continue
        i = c[0][0]
        n_jets += 1
        for k in nk:
            got = float(na[k][ie][j])
            exp, prec = expected(k, i)
            if not da["is_filled"][i]:
                exp = -1.0
            elif exp < 0 or (exp == 0 and not k[len(P):].startswith(("prob", "Charge"))):
                exp = -1.0  # guarded variables: '>0 ? x : -1'
            tol = max(abs(exp) * 2.0 ** -(prec - 1), 1e-7)
            worst[k] = max(worst[k], abs(got - exp) / tol)
ok = n_jets > 0 and all(v <= 1.0 for v in worst.values())
summ = {"nano": nano_path, "dump": dump_path, "n_jets_compared": n_jets, "n_branches": len(nk),
        "worst_usage_per_branch": worst, "pass": ok}
print(f"jets compared {n_jets}, branches {len(nk)}, max usage {max(worst.values()):.3f} -> {'PASS' if ok else 'FAIL'}")
print("worst:", sorted(worst.items(), key=lambda x: -x[1])[:5])
if out:
    json.dump(summ, open(out, "w"), indent=1)
sys.exit(0 if ok else 1)
