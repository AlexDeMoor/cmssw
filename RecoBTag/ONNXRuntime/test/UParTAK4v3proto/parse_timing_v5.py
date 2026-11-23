#!/usr/bin/env python3
"""V5: per-module real time per event from the framework TimeReport of testTiming_cfg.py (v3proto and UParT v2
in the same job, one thread, same events).

    python3 -I parse_timing_v5.py timing.log summary.json [n_jets_per_event]
"""
import json
import re
import sys

log, out = sys.argv[1], sys.argv[2]
jets_per_event = float(sys.argv[3]) if len(sys.argv) > 3 else None
text = open(log).read()
block = text.split("---------- Module Summary ---[Real sec]----")[1].split("T---Report end!")[0]
times = {}
for line in block.splitlines():
    m = re.match(r"TimeReport\s+([0-9.eE+-]+)\s+([0-9.eE+-]+)\s+([0-9.eE+-]+)\s+(\S+)", line)
    if m:
        times[m.group(4)] = float(m.group(1))

groups = {
    "v3proto TagInfos": [k for k in times if k == "pfUnifiedParticleTransformerAK4v3protoTagInfos"],
    "v3proto JetTags (ONNX)": [k for k in times if k == "pfUnifiedParticleTransformerAK4v3protoJetTags"],
    "v3proto discriminators": [k for k in times if k == "pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags"],
    "v2 TagInfos": [k for k in times if k.startswith("pfUnifiedParticleTransformerAK4TagInfos")],
    "v2 JetTags (ONNX)": [k for k in times if k.startswith("pfUnifiedParticleTransformerAK4JetTags")],
    "v2 discriminators": [k for k in times if k.startswith("pfUnifiedParticleTransformerAK4DiscriminatorsJetTags")],
}
res = {"log": log, "unit": "seconds per event (real time, 1 thread)", "groups": {}, "modules": times}
for g, mods in groups.items():
    res["groups"][g] = {"modules": mods, "per_event": sum(times[m] for m in mods)}
    if jets_per_event:
        res["groups"][g]["per_jet_ms"] = 1e3 * res["groups"][g]["per_event"] / jets_per_event
v3 = res["groups"]["v3proto JetTags (ONNX)"]["per_event"]
v2 = res["groups"]["v2 JetTags (ONNX)"]["per_event"]
res["ratio_onnx_v3proto_over_v2"] = v3 / v2 if v2 > 0 else None
v3t = sum(res["groups"][g]["per_event"] for g in res["groups"] if g.startswith("v3proto"))
v2t = sum(res["groups"][g]["per_event"] for g in res["groups"] if g.startswith("v2"))
res["ratio_total_v3proto_over_v2"] = v3t / v2t if v2t > 0 else None
json.dump(res, open(out, "w"), indent=1)
for g, v in res["groups"].items():
    print(f"  {g:26s} {1e3 * v['per_event']:8.2f} ms/event" + (f"  {v['per_jet_ms']:.2f} ms/jet" if 'per_jet_ms' in v else ""))
print(f"  ONNX ratio v3proto/v2 = {res['ratio_onnx_v3proto_over_v2']:.2f}, total ratio = {res['ratio_total_v3proto_over_v2']:.2f}")
