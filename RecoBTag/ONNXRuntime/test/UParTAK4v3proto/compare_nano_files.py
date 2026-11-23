#!/usr/bin/env python3
"""Compare two nano files, matching events on the event number (multi-stream jobs may reorder events).

    python3 -I compare_nano_files.py a.root b.root [--all-common] [--json summary.json]

default       : the Jet_btagUParT_v3proto_AK4* branches of the two files must be identical
                (thread-safety check: 4 threads vs 1 thread).
--all-common  : every branch present in both files must be identical, and the extra branches of b are listed
                (non-invasiveness check: default nano vs nano with the v3proto customisation).
"""
import json
import sys

import numpy as np
import uproot

args = [x for x in sys.argv[1:] if not x.startswith("--")]
all_common = "--all-common" in sys.argv
out = sys.argv[sys.argv.index("--json") + 1] if "--json" in sys.argv else None
if out in args:
    args.remove(out)
a = uproot.open(args[0])["Events"]
b = uproot.open(args[1])["Events"]
ka, kb = set(a.keys()), set(b.keys())
if all_common:
    keys = sorted(ka & kb)
else:
    keys = sorted(k for k in ka & kb if k.startswith("Jet_btagUParT_v3proto_AK4"))
ea = a["event"].array(library="np")
eb = b["event"].array(library="np")
pos = {int(e): i for i, e in enumerate(eb)}
common = [(i, pos[int(e)]) for i, e in enumerate(ea) if int(e) in pos]
ia = np.array([i for i, _ in common], dtype=int)
ib = np.array([j for _, j in common], dtype=int)
differing = []
for k in keys:
    x = a[k].array(library="np")[ia]
    y = b[k].array(library="np")[ib]
    if x.dtype == object:
        same = len(x) == len(y) and all(np.array_equal(u, v, equal_nan=True) for u, v in zip(x, y))
    else:
        same = np.array_equal(x, y, equal_nan=True)
    if not same:
        differing.append(k)
res = {"a": args[0], "b": args[1], "mode": "all common branches" if all_common else "v3proto branches",
       "events_compared": len(common), "branches_compared": len(keys), "branches_differing": differing,
       "branches_only_in_b": sorted(kb - ka), "branches_only_in_a": sorted(ka - kb),
       "pass": len(common) > 0 and not differing}
print(f"{res['mode']}: events {len(common)}, branches {len(keys)}, differing {len(differing)}, "
      f"only in b {len(res['branches_only_in_b'])}, only in a {len(res['branches_only_in_a'])} -> "
      f"{'PASS' if res['pass'] else 'FAIL'}")
if out:
    json.dump(res, open(out, "w"), indent=1)
sys.exit(0 if res["pass"] else 1)
