#!/usr/bin/env python3
"""Generate DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h from io_spec.json.

The C++ feature order of every v3proto input block must come from the model's io_spec.json,
never from a hand-typed list. Re-run this script whenever the model export changes:

    python3 -I generate_feature_index.py <io_spec.json> <output header> [<output python module>]

The optional python module carries the output class lists for the python configuration (nano variables,
discriminators); the JetTag instance names are derived from them exactly as in the C++ ONNX producer.
"""
import json
import sys

spec_path, out_path = sys.argv[1], sys.argv[2]
py_out = sys.argv[3] if len(sys.argv) > 3 else None
spec = json.load(open(spec_path))

order = ["jet", "cpf", "npf", "vtx", "lt", "pair"]
assert list(spec["inputs"]) == order, f"unexpected input order {list(spec['inputs'])}"

lines = [
    "// GENERATED FILE - do not edit by hand.",
    "// Source: io_spec.json of the UParT v3 prototype export",
    f"//   model      : {spec['model_name']} (config {spec['config']}, opset {spec['opset']})",
    f"//   checkpoint : sha256 {spec['checkpoint_sha256']}",
    "// Generator: RecoBTag/FeatureTools/test/UParTAK4v3proto/generate_feature_index.py",
    "#ifndef DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatureIndex_h",
    "#define DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatureIndex_h",
    "",
    "#include <array>",
    "",
    "namespace btagbtvdeep {",
    "  namespace v3proto {",
    "",
    f'    constexpr const char* kModelName = "{spec["model_name"]}";',
    f'    constexpr const char* kCheckpointSha256 = "{spec["checkpoint_sha256"]}";',
    "",
]
for blk in order:
    feats = spec["inputs"][blk]["features"]
    max_rows = spec["inputs"][blk]["max_rows"]
    lines.append(f"    // input '{blk}': shape {spec['inputs'][blk]['shape']}")
    lines.append(f"    namespace {blk} {{")
    lines.append(f'      constexpr const char* kInputName = "{blk}";')
    lines.append(f"      constexpr unsigned int kNFeatures = {len(feats)};")
    if max_rows is not None:
        lines.append(f"      constexpr unsigned int kMaxRows = {max_rows};  // trained maximum (rows beyond are dropped in-graph)")
    lines.append("      enum Index : unsigned int {")
    for i, f in enumerate(feats):
        lines.append(f"        {f} = {i},")
    lines.append("      };")
    lines.append("      constexpr std::array<const char*, kNFeatures> kNames = {{")
    for f in feats:
        lines.append(f'          "{f}",')
    lines.append("      }};")
    lines.append(f"    }}  // namespace {blk}")
    lines.append("")
# output class lists, parsed from the output descriptions ("softmax over [...]")
import ast
import re
for out, ns in (("flavour_probs", "flavour"), ("charge_probs", "charge")):
    desc = spec["outputs"][out]["description"]
    classes = ast.literal_eval(re.search(r"\[.*\]", desc).group(0))
    assert len(classes) == spec["outputs"][out]["shape"][1], (out, len(classes))
    lines.append(f"    // output '{out}': {desc[:60]}...")
    lines.append(f"    namespace {ns} {{")
    lines.append(f'      constexpr const char* kOutputName = "{out}";')
    lines.append(f"      constexpr unsigned int kNClasses = {len(classes)};")
    lines.append("      constexpr std::array<const char*, kNClasses> kClasses = {{")
    for c in classes:
        lines.append(f'          "{c}",')
    lines.append("      }};")
    lines.append(f"    }}  // namespace {ns}")
    lines.append("")
lines += [
    "  }  // namespace v3proto",
    "}  // namespace btagbtvdeep",
    "",
    "#endif",
    "",
]
open(out_path, "w").write("\n".join(lines))
# keep the generated header in the CMSSW code style (scram b code-format does not touch untracked files)
import shutil
import subprocess

if shutil.which("clang-format"):
    subprocess.run(["clang-format", "-i", out_path], check=True)
print("wrote", out_path)

if py_out:
    cls = {}
    for out in ("flavour_probs", "charge_probs"):
        desc = spec["outputs"][out]["description"]
        cls[out] = ast.literal_eval(re.search(r"\[.*\]", desc).group(0))
    py = [
        "# GENERATED FILE - do not edit by hand (RecoBTag/FeatureTools/test/UParTAK4v3proto/generate_feature_index.py)",
        f"# model {spec['model_name']}, checkpoint sha256 {spec['checkpoint_sha256']}",
        "",
        f"FLAVOUR_CLASSES = {cls['flavour_probs']!r}",
        f"CHARGE_CLASSES = {cls['charge_probs']!r}",
        "",
        "",
        "def flavourInstance(c):",
        "    # JetTag instance of a flavour probability (as UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer)",
        "    return 'prob' + c.replace('_', '')",
        "",
        "",
        "def chargeInstance(c):",
        "    # JetTag instance of a charge-class probability (as UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer)",
        "    n = c.replace('_', '')",
        "    return 'charge' + n[0].upper() + n[1:]",
        "",
        "",
        "def kcInstance(kc):",
        "    return 'BvsAllkc' + ('%.2f' % kc).replace('.', 'p')",
        "",
    ]
    open(py_out, "w").write("\n".join(py))
    print("wrote", py_out)
