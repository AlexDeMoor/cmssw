#!/usr/bin/env python3
"""Convert the b-hive export's test_vectors.npz to JSON for the CMSSW model-closure test (V1).

    python3 -I npz_to_json.py <export dir>/test_vectors.npz <export dir>/io_spec.json out.json

Every case keeps its inputs (in_<case>_<input>) and the expected ORT outputs (out_<case>_<output>) with their
shapes. float32 values are written with repr(float(x)), which round-trips exactly to the same float32.
"""
import json
import sys

import numpy as np

npz_path, spec_path, out_path = sys.argv[1:4]
v = np.load(npz_path)
spec = json.load(open(spec_path))
inputs = list(spec["inputs"])
outputs = list(spec["outputs"])
cases = sorted({k.split("_")[1] for k in v.files if k.startswith("in_")}, key=int)

doc = {"inputs": inputs, "outputs": outputs, "cases": []}
for c in cases:
    case = {"name": c, "inputs": {}, "outputs": {}}
    for n in inputs:
        a = v[f"in_{c}_{n}"].astype(np.float32)
        case["inputs"][n] = {"shape": list(a.shape), "data": [float(x) for x in a.ravel()]}
    case["batch"] = int(v[f"in_{c}_{inputs[0]}"].shape[0])
    for n in outputs:
        key = f"out_{c}_{n}"
        if key not in v.files:
            raise SystemExit(f"missing {key}")
        a = v[key].astype(np.float32)
        case["outputs"][n] = {"shape": list(a.shape), "data": [float(x) for x in a.ravel()]}
    doc["cases"].append(case)
json.dump(doc, open(out_path, "w"))
print(f"wrote {out_path}: {len(cases)} cases, inputs {inputs}, outputs {outputs}")
