#!/usr/bin/env python3
"""V2 input closure: DeepNtuplizer training-format ntuple vs the CMSSW v3proto input dump, on the same events.

    python3 -I compare_inputs_v2.py ntuple.root dump.root io_spec.json summary.json

Run it in an environment whose uproot reads RNTuple (CMSSW_16_0_9: uproot 5.6.6).
- Jets are joined on (event, raw jet pt, raw jet eta) - never on order. Exact float equality first; jets whose
  keys differ in the last bits are paired with the nearest jet of the same event (|dpt|/pt < 1e-4, |deta| < 1e-3).
- The ntuple blocks are truncated to the model caps (32/20/6/6/300) as b-hive did; the dump already is.
- Per feature: rows compared, fraction bit-identical, fraction within 1e-5 relative, max |deviation|.
- Per block: jets with a different row count, and jets whose rows agree only as a multiset (slot order).
"""
import json
import sys
from collections import defaultdict

import awkward as ak
import numpy as np
import uproot

ntuple_path, dump_path, spec_path, out_path = sys.argv[1:5]
spec = json.load(open(spec_path))
caps = {"cpf": 32, "npf": 20, "vtx": 6, "lt": 6, "pair": 300}
dump_counts = {"cpf": "n_Cpfcand", "npf": "n_Npfcand", "vtx": "n_sv", "lt": "n_v0", "pair": "n_Cpfpairs"}

# ------------------------------------------------------------------ read
nt = uproot.open(ntuple_path)["tree"]
nt_keys = set(nt.keys())
feat = {b: spec["inputs"][b]["features"] for b in spec["inputs"]}
need = ["event_no"] + feat["jet"] + [f for b in caps for f in feat[b]]
missing = [f for f in need if f not in nt_keys]
if missing:
    raise SystemExit(f"ntuple lacks fields: {missing}")
N = nt.arrays(need, library="ak")
dt = uproot.open(dump_path)["v3protoDump/tree"]
D = dt.arrays(["event", "is_filled"] + list(dump_counts.values()) + feat["jet"] + [f for b in caps for f in feat[b]],
              library="ak")
D = D[D.is_filled == 1]

# ------------------------------------------------------------------ join
dump_by_event = defaultdict(list)
for i, (e, pt, eta) in enumerate(zip(ak.to_numpy(D.event), ak.to_numpy(D.jet_pt), ak.to_numpy(D.jet_eta))):
    dump_by_event[int(e)].append((i, float(pt), float(eta)))
pairs, n_exact, n_near, n_unmatched = [], 0, 0, 0
for j, (e, pt, eta) in enumerate(zip(ak.to_numpy(N.event_no), ak.to_numpy(N.jet_pt), ak.to_numpy(N.jet_eta))):
    cands = dump_by_event.get(int(e), [])
    hit = [c for c in cands if c[1] == pt and c[2] == eta]
    if hit:
        pairs.append((j, hit[0][0])); n_exact += 1; continue
    near = [c for c in cands if abs(c[1] - pt) / max(pt, 1e-6) < 1e-4 and abs(c[2] - eta) < 1e-3]
    if near:
        pairs.append((j, near[0][0])); n_near += 1
    else:
        n_unmatched += 1
nj, dj = np.array([p[0] for p in pairs]), np.array([p[1] for p in pairs])
print(f"ntuple jets {len(N)}, dump filled jets {len(D)}, matched {len(pairs)} (exact keys {n_exact}, "
      f"nearest {n_near}), ntuple jets without dump partner {n_unmatched}")

res = {"ntuple": ntuple_path, "dump": dump_path, "n_ntuple_jets": len(N), "n_dump_jets": len(D),
       "n_matched": len(pairs), "n_exact_key": n_exact, "n_nearest_key": n_near, "n_unmatched": n_unmatched,
       "features": {}, "blocks": {}}

# ------------------------------------------------------------------ jet features
for f in feat["jet"]:
    a = ak.to_numpy(N[f])[nj].astype(np.float32)
    b = ak.to_numpy(D[f])[dj].astype(np.float32)
    d = np.abs(a.astype(np.float64) - b)
    res["features"][f] = {"rows": int(len(a)), "frac_identical": float(np.mean(a == b)) if len(a) else None,
                          "frac_close": float(np.mean(d <= 1e-5 * np.maximum(1, np.abs(a)))) if len(a) else None,
                          "max_abs_dev": float(d.max()) if len(a) else None}

# ------------------------------------------------------------------ candidate blocks
for blk, cap in caps.items():
    fs = feat[blk]
    Nb = {f: N[f][nj] for f in fs}
    Db = {f: D[f][dj] for f in fs}
    n_nt = ak.to_numpy(ak.num(Nb[fs[0]]))
    n_nt_cap = np.minimum(n_nt, cap)
    n_dp = ak.to_numpy(ak.num(Db[fs[0]]))
    count_mismatch = int(np.sum(n_nt_cap != n_dp))
    same = n_nt_cap == n_dp
    # slot-by-slot comparison on jets with the same row count
    rows_total = 0
    stats = {}
    for f in fs:
        a = ak.flatten(Nb[f][same][:, :cap]) if same.any() else ak.Array([])
        b = ak.flatten(Db[f][same]) if same.any() else ak.Array([])
        a = ak.to_numpy(a).astype(np.float32)
        b = ak.to_numpy(b).astype(np.float32)
        d = np.abs(a.astype(np.float64) - b)
        stats[f] = {"rows": int(len(a)), "frac_identical": float(np.mean(a == b)) if len(a) else None,
                    "frac_close": float(np.mean(d <= 1e-5 * np.maximum(1, np.abs(a)))) if len(a) else None,
                    "max_abs_dev": float(d.max()) if len(a) else None}
        rows_total = len(a)
    res["features"].update(stats)
    # slot-order agreement: rows identical as ordered lists vs as multisets
    order_ok = multiset_only = 0
    for k in np.where(same)[0]:
        A = np.stack([ak.to_numpy(Nb[f][k][:cap]).astype(np.float32) for f in fs], axis=1) if n_dp[k] else np.zeros((0, len(fs)))
        B = np.stack([ak.to_numpy(Db[f][k]).astype(np.float32) for f in fs], axis=1) if n_dp[k] else np.zeros((0, len(fs)))
        if np.array_equal(A, B):
            order_ok += 1
        elif len(A) and np.array_equal(A[np.lexsort(A.T[::-1])], B[np.lexsort(B.T[::-1])]):
            multiset_only += 1
    res["blocks"][blk] = {"jets": int(len(pairs)), "row_count_mismatch": count_mismatch, "rows_compared": int(rows_total),
                          "jets_rows_identical_in_order": int(order_ok), "jets_identical_as_multiset_only": int(multiset_only),
                          "jets_other_differences": int(same.sum() - order_ok - multiset_only)}

json.dump(res, open(out_path, "w"), indent=1)
print(json.dumps(res["blocks"], indent=1))
worst = sorted(((f, s) for f, s in res["features"].items() if s["rows"]), key=lambda x: x[1]["frac_identical"])[:15]
print("lowest bit-identical fractions:")
for f, s in worst:
    print(f"  {f:32s} rows={s['rows']:6d} identical={s['frac_identical']:.5f} close={s['frac_close']:.5f} maxdev={s['max_abs_dev']:.3g}")
