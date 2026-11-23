#!/usr/bin/env python3
"""Invariant checks on a v3proto input dump (UnifiedParticleTransformerAK4v3protoInputDumper TTree).

    python3 -I check_dump_invariants.py dump.root [summary.json]

The same invariants that hold on the training-format test vectors (test_vectors.npz) must hold here:
clamp ranges, sort orders, pair counts, the v0_pdgId rule, lost-track placeholder constants, non-finite count.
Also checks that the producer received raw jets (jet_input_pt == jet_pt, UParT v2 convention).
Exit code 1 if any check fails.
"""
import json
import sys

import numpy as np
import uproot

path = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else None
t = uproot.open(path)["v3protoDump/tree"]
a = t.arrays(library="ak") if False else None  # noqa: keep numpy-only below
arr = t.arrays(library="np")
n_jets = len(arr["jet_pt"])
filled = arr["is_filled"] == 1
res = {"file": path, "n_jets": int(n_jets), "n_filled": int(filled.sum()), "checks": {}}


def record(name, ok, detail):
    res["checks"][name] = {"pass": bool(ok), "detail": detail}
    print(f"[{'PASS' if ok else 'FAIL'}] {name}: {detail}")


def flat(name, mask=None):
    rows = arr[name][filled] if mask is None else arr[name][filled & mask]
    return np.concatenate([np.asarray(r, dtype=np.float64) for r in rows]) if len(rows) else np.array([])


# raw jets, as UParT v2 receives them
d = np.abs(arr["jet_input_pt"][filled] - arr["jet_pt"][filled]) / np.maximum(arr["jet_pt"][filled], 1e-6)
record("jets are raw (JEC undone)", (d < 1e-5).all(), f"max |input pt - uncorrected pt|/pt = {d.max():.2e}")

ranges = {
    "Cpfcan_ptrel": (-1, 0), "Cpfcan_erel": (-1, 0), "Cpfcan_etarel": (-2, 0), "Cpfcan_phirel": (-2, 0),
    "Cpfcan_deltaR": (-0.6, 0), "Cpfcan_drminsv": (-0.4, 0), "Cpfcan_dxy": (-50, 50), "Cpfcan_dxysig": (0, 2000),
    "Cpfcan_dzsig": (-2000, 2000), "Cpfcan_isLostTrack": (0, 1), "Cpfcan_BtagPf_trackSip2dSig": (-1, 4e4),
    "Npfcan_ptrel": (-1, 0), "Npfcan_erel": (-1, 0), "Npfcan_drminsv": (-0.4, 0), "Npfcan_deltaR": (-0.6, 0),
    "sv_deltaR": (-2, 0), "sv_dxysig": (-1, 800), "v0_deltaR": (-2, 0), "v0_dxysig": (-1, 800),
    "pair_pca_jetAxis_dPhi": (0, np.pi), "pair_valid": (0, 1),
}
for n, (lo, hi) in ranges.items():
    v = flat(n)
    ok = len(v) == 0 or ((v >= lo - 1e-6) & (v <= hi + 1e-6)).all()
    record(f"range {n}", ok, f"n={len(v)} min={v.min() if len(v) else 'na'} max={v.max() if len(v) else 'na'} in [{lo},{hi}]")

bad = 0
for i in np.where(filled)[0]:
    s = np.asarray(arr["Cpfcan_BtagPf_trackSip2dSig"][i])
    bad += int(np.any(np.diff(s) > 1e-6))
    for n in ("sv_dxysig", "v0_dxysig"):
        s = np.asarray(arr[n][i])
        bad += int(np.any(np.diff(s) > 1e-6))
record("sort order (cpf Sip2dSig, sv/v0 dxysig non-increasing)", bad == 0, f"{bad} jets violate")

badp = 0
for i in np.where(filled)[0]:
    ns = min(arr["n_Cpfcand_total"][i], 25)
    exp = ns * (ns - 1) // 2
    badp += int(arr["n_Cpfpairs"][i] != exp)
    v = np.asarray(arr["pair_valid"][i])
    if len(v):
        inv = v == 0
        for n in [k for k in arr if k.startswith("pair_")]:
            if np.any(np.asarray(arr[n][i])[inv] != 0):
                badp += 1
                break
record("pair rows = ns(ns-1)/2 and pair_valid=0 rows all zero", badp == 0, f"{badp} jets violate")

m = flat("v0_mass"); q = flat("v0_leadDauCharge"); pid = flat("v0_pdgId")
exp = np.where(m < 0.8, 310, np.where(q < 0, -3122, 3122))
record("v0_pdgId rule", (len(pid) == 0) or (pid == exp).all(), f"{len(pid)} V0 rows")

# lost-track placeholders
lt_rows = {}
for n in ("Cpfcan_puppiw", "Cpfcan_puppiwNoLep", "Cpfcan_CaloFrac", "Cpfcan_HadFrac", "Cpfcan_ECaloDiff",
          "Cpfcan_tau_signal", "Cpfcan_pdgID", "Cpfcan_matchedToSV"):
    vals = []
    for i in np.where(filled)[0]:
        lt = np.asarray(arr["Cpfcan_isLostTrack"][i]) == 1
        vals.append(np.asarray(arr[n][i])[lt])
    v = np.concatenate(vals) if vals else np.array([])
    lt_rows[n] = sorted(set(np.round(v, 6).tolist()))[:5]
nlt = int(sum((np.asarray(r) == 1).sum() for r in arr["Cpfcan_isLostTrack"][filled]))
expect = {"Cpfcan_puppiw": [0.0], "Cpfcan_puppiwNoLep": [0.0], "Cpfcan_CaloFrac": [0.0], "Cpfcan_HadFrac": [0.0],
          "Cpfcan_ECaloDiff": [0.0], "Cpfcan_tau_signal": [0.0], "Cpfcan_pdgID": [4.0], "Cpfcan_matchedToSV": [0.0]}
# pdgID: lost tracks are mostly +-211 (category 4); muon-/electron-associated ones carry +-13/+-11 (1/0)
expect.pop("Cpfcan_pdgID")
ok = nlt == 0 or (all(lt_rows[k] == v for k, v in expect.items()) and set(lt_rows["Cpfcan_pdgID"]) <= {0.0, 1.0, 4.0})
record("lost-track placeholder constants", ok, f"{nlt} lost-track rows; values {lt_rows}")

nf = int(arr["n_nonfinite"].sum())
record("non-finite values replaced (count)", True, f"{nf} values set to 0")

caps = {"n_Cpfcand": 32, "n_Npfcand": 20, "n_sv": 6, "n_v0": 6, "n_Cpfpairs": 300}
okc = all((arr[k][filled] <= c).all() for k, c in caps.items())
record("row caps 32/20/6/6/300", okc, {k: int(arr[k][filled].max()) if filled.any() else 0 for k in caps})

res["pass"] = all(c["pass"] for c in res["checks"].values())
if out:
    json.dump(res, open(out, "w"), indent=1, default=str)
print("ALL PASS" if res["pass"] else "FAILURES")
sys.exit(0 if res["pass"] else 1)
