#!/usr/bin/env python3
"""V3 score closure: model scores from the DeepNtuplizer ntuple inputs vs from the CMSSW v3proto inputs, same jets.

    python3 -I compare_scores_v3.py ntuple.root dump.root model.onnx io_spec.json summary.json [label]

Both input sets go through the same python onnxruntime session (the CMSSW producer itself reproduces python ORT
on its own tensors to < 1e-6, see check_scores_vs_python_ort.py), so the residuals here are purely the effect of
input differences. Jets are joined on (event, raw pt, eta) as in compare_inputs_v2.py; the ntuple is truncated to
the trained row caps.
"""
import json
import sys
from collections import defaultdict

import awkward as ak
import numpy as np
import onnxruntime as ort
import uproot

ntuple_path, dump_path, model, spec_path, out_path = sys.argv[1:6]
label = sys.argv[6] if len(sys.argv) > 6 else ""
spec = json.load(open(spec_path))
caps = {"cpf": 32, "npf": 20, "vtx": 6, "lt": 6, "pair": 300}
feat = {b: spec["inputs"][b]["features"] for b in spec["inputs"]}
allf = feat["jet"] + [f for b in caps for f in feat[b]]

N = uproot.open(ntuple_path)["tree"].arrays(["event_no"] + allf, library="ak")
D = uproot.open(dump_path)["v3protoDump/tree"].arrays(["event", "is_filled"] + allf, library="ak")
D = D[D.is_filled == 1]

byev = defaultdict(list)
for i, (e, pt, eta) in enumerate(zip(ak.to_numpy(D.event), ak.to_numpy(D.jet_pt), ak.to_numpy(D.jet_eta))):
    byev[int(e)].append((i, float(pt), float(eta)))
pairs = []
for j, (e, pt, eta) in enumerate(zip(ak.to_numpy(N.event_no), ak.to_numpy(N.jet_pt), ak.to_numpy(N.jet_eta))):
    c = [x for x in byev.get(int(e), []) if abs(x[1] - pt) / max(pt, 1e-6) < 1e-4 and abs(x[2] - eta) < 1e-3]
    if c:
        pairs.append((j, c[0][0]))

so = ort.SessionOptions()
so.intra_op_num_threads = 1
sess = ort.InferenceSession(model, so, providers=["CPUExecutionProvider"])
outs = [o.name for o in sess.get_outputs()]


def feeds(A, i):
    f = {"jet": np.array([[A[x][i] for x in feat["jet"]]], dtype=np.float32)}
    for blk, cap in caps.items():
        n = min(len(A[feat[blk][0]][i]), cap)
        if n == 0:
            f[blk] = np.zeros((1, 1, len(feat[blk])), dtype=np.float32)
        else:
            f[blk] = np.stack([np.asarray(A[x][i][:cap], dtype=np.float32) for x in feat[blk]], axis=1)[None]
    return f


def scores(r):
    p = r["flavour_probs"][0]
    b, c, l = p[0], p[1], p[2] + p[3]
    return {"probb": p[0], "probc": p[1], "probuds": p[2], "probg": p[3], "probtau": p[6],
            "BvsAll": b / (b + c + l), "BvsL": b / (b + l), "CvsL": c / (c + l), "CvsB": c / (c + b),
            "BvsAll_kc0p05": b / (b + 0.05 * c + 0.95 * l), "QvsG": p[2] / (p[2] + p[3]),
            "ptcorr": float(np.exp(r["regr_jet_polar"][0][0][0])),
            "charge_maxabs": None}


diffs = defaultdict(list)
charge_max = []
for j, i in pairs:
    rn = dict(zip(outs, sess.run(None, feeds(N, j))))
    rd = dict(zip(outs, sess.run(None, feeds(D, i))))
    sn, sd = scores(rn), scores(rd)
    for k in sn:
        if k == "charge_maxabs":
            continue
        diffs[k].append(abs(sn[k] - sd[k]))
    charge_max.append(float(np.max(np.abs(rn["charge_probs"] - rd["charge_probs"]))))
diffs["charge_probs(max over classes)"] = charge_max

summary = {"label": label, "ntuple": ntuple_path, "dump": dump_path, "n_jets": len(pairs), "outputs": {}}
for k, v in diffs.items():
    v = np.asarray(v, dtype=np.float64)
    summary["outputs"][k] = {"max": float(v.max()), "p99": float(np.quantile(v, 0.99)), "p999": float(np.quantile(v, 0.999)),
                             "median": float(np.median(v)), "frac_below_1e-4": float(np.mean(v < 1e-4)),
                             "frac_exact": float(np.mean(v == 0))}
summary["pass_1e-4"] = all(s["max"] < 1e-4 for s in summary["outputs"].values())
json.dump(summary, open(out_path, "w"), indent=1)
np.savez(out_path.replace(".json", "_residuals.npz"), **{k.replace("(", "_").replace(")", "").replace(" ", "_"): np.asarray(v)
                                                       for k, v in diffs.items()})
print(f"[{label}] jets {len(pairs)}  pass(max<1e-4)={summary['pass_1e-4']}")
for k, s in summary["outputs"].items():
    print(f"  {k:32s} max={s['max']:.2e} p99.9={s['p999']:.2e} p99={s['p99']:.2e} <1e-4: {s['frac_below_1e-4']:.4f} exact: {s['frac_exact']:.4f}")
