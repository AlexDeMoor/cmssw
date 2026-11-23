#!/usr/bin/env python3
"""Producer-level closure: rebuild each jet's six input tensors from a v3proto dump (inputs + scores), run them
through python onnxruntime, and compare with the scores published by the CMSSW JetTags/discriminator producers.

    python3 -I check_scores_vs_python_ort.py dump.root model.onnx io_spec.json [summary.json]

Checks the tensor assembly of the ONNX producer (row order, >= 1 row, zero padding, shapes), the derived
quantities (exp of the log-pt regression, kc-weighted b-vs-all) and the BTagProbabilityToDiscriminator ratios.
"""
import json
import sys

import numpy as np
import onnxruntime as ort
import uproot

dump, model, spec_path = sys.argv[1:4]
out = sys.argv[4] if len(sys.argv) > 4 else None
spec = json.load(open(spec_path))
t = uproot.open(dump)["v3protoDump/tree"]
arr = t.arrays(library="np")
filled = np.where(arr["is_filled"] == 1)[0]

so = ort.SessionOptions()
so.intra_op_num_threads = 1
sess = ort.InferenceSession(model, so, providers=["CPUExecutionProvider"])

counts = {"cpf": "n_Cpfcand", "npf": "n_Npfcand", "vtx": "n_sv", "lt": "n_v0", "pair": "n_Cpfpairs"}
flav = ["probb", "probc", "probuds", "probg", "probele", "probmu", "probtau", "probtauele", "probtaumu"]
assert [("prob" + c.replace("_", "")) for c in eval(spec["outputs"]["flavour_probs"]["description"].split("over ")[1])] == flav


def charge_inst(c):
    n = c.replace("_", "")
    return "charge" + n[0].upper() + n[1:]


import ast
import re

charge_classes = ast.literal_eval(re.search(r"\[.*\]", spec["outputs"]["charge_probs"]["description"]).group(0))
charge = [charge_inst(c) for c in charge_classes]

maxdiff = {}
n_eval = 0
for i in filled:
    feeds = {"jet": np.array([[arr[f][i] for f in spec["inputs"]["jet"]["features"]]], dtype=np.float32)}
    for blk, cnt in counts.items():
        n = int(arr[cnt][i])
        feats = spec["inputs"][blk]["features"]
        if n == 0:
            m = np.zeros((1, 1, len(feats)), dtype=np.float32)
        else:
            m = np.stack([np.asarray(arr[f][i], dtype=np.float32) for f in feats], axis=1)[None, :, :]
        feeds[blk] = m
    res = dict(zip([o.name for o in sess.get_outputs()], sess.run(None, feeds)))
    p = res["flavour_probs"][0]
    expect = {flav[k]: p[k] for k in range(9)}
    expect.update({charge[k]: res["charge_probs"][0][k] for k in range(len(charge))})
    rp = res["regr_jet_polar"][0]
    expect.update({"ptcorr": np.exp(rp[0][0]), "ptreslow": np.exp(rp[0][1]), "ptreshigh": np.exp(rp[0][2]),
                   "taupi0": res["tau_pi0_prob"][0]})
    b, c, l = p[0], p[1], p[2] + p[3]
    expect["BvsAllkc0p05"] = b / (b + 0.05 * c + 0.95 * l)
    expect.update({"BvsAll": b / (b + c + l), "BvsL": b / (b + l), "BvsC": b / (b + c), "CvsL": c / (c + l),
                   "CvsB": c / (c + b), "QvsG": p[2] / (p[2] + p[3]), "TauVsJet": p[6] / (p[6] + b + c + l),
                   "TauVsEle": p[6] / (p[6] + p[4]), "TauVsMu": p[6] / (p[6] + p[5])})
    for k, v in expect.items():
        got = arr["score_" + k][i]
        maxdiff[k] = max(maxdiff.get(k, 0.0), abs(float(got) - float(v)))
    n_eval += 1

# jets without a filled TagInfo must carry -1
unfilled = np.where(arr["is_filled"] == 0)[0]
bad_unfilled = int(sum(any(arr["score_" + k][i] != -1 for k in flav) for i in unfilled))

worst = max(maxdiff.values()) if maxdiff else float("nan")
ok = worst < 1e-4 and bad_unfilled == 0
summary = {"dump": dump, "n_jets_filled": n_eval, "n_jets_unfilled": int(len(unfilled)),
           "unfilled_not_minus1": bad_unfilled, "max_abs_diff_per_output": maxdiff, "worst": worst,
           "tolerance": 1e-4, "pass": ok, "ort_version": ort.__version__}
print(json.dumps({k: v for k, v in summary.items() if k != "max_abs_diff_per_output"}, indent=1))
print("largest diffs:", sorted(maxdiff.items(), key=lambda x: -x[1])[:6])
if out:
    json.dump(summary, open(out, "w"), indent=1, default=float)
sys.exit(0 if ok else 1)
