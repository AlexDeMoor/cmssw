#!/usr/bin/env python3
"""V4 physics sanity on a nano file with the v3proto customisation: tagger distributions per hadron flavour and
ROC curves of v3proto vs UParT v2 (both from the same nano), plus spike checks. Writes PNG/PDF figures and a JSON
summary.

    python3 -I physics_sanity_v4.py nano.root outdir [summary.json] [exclude_events.json]
(exclude_events.json: event numbers to drop, e.g. events also present in the training ntuples)
Jets: |eta| < 2.5, pt > 20 GeV (nano pt), both taggers valid (>= 0). Truth: Jet_hadronFlavour (5 b, 4 c, 0 light).
Lepton cleaning (default for the figures): jets within dR < 0.4 of a GenDressedLepton or GenVisTau with pt > 10 GeV
are removed (prompt leptons and taus are hadronFlavour 0 but not light-quark/gluon jets). Numbers are reported for
both the cleaned and the uncleaned sample.
"""
import json
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot

path, outdir = sys.argv[1], sys.argv[2]
summ_path = sys.argv[3] if len(sys.argv) > 3 else os.path.join(outdir, "v4_physics_sanity.json")
exclude = set(json.load(open(sys.argv[4]))) if len(sys.argv) > 4 else set()
os.makedirs(outdir, exist_ok=True)

# dataviz reference palette (light mode): categorical slot 1 = v3proto, slot 2 = UParT v2
V3, V2 = "#2a78d6", "#eb6834"
SURFACE, INK, INK2, GRID = "#fcfcfb", "#0b0b0b", "#52514e", "#e6e5e1"
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 12, "figure.facecolor": SURFACE,
                     "axes.facecolor": SURFACE, "savefig.facecolor": SURFACE, "axes.edgecolor": "#8a8985",
                     "axes.labelcolor": INK2, "xtick.color": INK2, "ytick.color": INK2})

P = "Jet_btagUParT_v3proto_AK4"
br = ["event", "Jet_pt", "Jet_eta", "Jet_hadronFlavour", "Jet_btagUParTAK4B", "Jet_btagUParTAK4CvL", "Jet_btagUParTAK4CvB",
      P + "B", P + "BvsAll_kc0p05", P + "BvsL", P + "BvsC", P + "CvL", P + "CvB", P + "RegPtRawCorr",
      "Jet_rawFactor", "Jet_genJetIdx", "GenJet_pt", "Jet_phi"] + [P + "prob" + c for c in
      ("b", "c", "uds", "g", "ele", "mu", "tau", "tauele", "taumu")] + \
     ["GenDressedLepton_pt", "GenDressedLepton_eta", "GenDressedLepton_phi", "GenVisTau_pt", "GenVisTau_eta", "GenVisTau_phi"]
t = uproot.open(path)["Events"]
a = t.arrays(br, library="np")
keep_ev = np.array([int(e) not in exclude for e in a["event"]])
a = {k: v[keep_ev] for k, v in a.items()}
flat = {k: np.concatenate(a[k]) for k in br if k.startswith("Jet_")}
pt, eta, hf = flat["Jet_pt"], flat["Jet_eta"], flat["Jet_hadronFlavour"]


def lepton_clean():
    out = []
    for ev in range(len(a["Jet_eta"])):
        je, jp = a["Jet_eta"][ev], a["Jet_phi"][ev]
        ok = np.ones(len(je), dtype=bool)
        for pre in ("GenDressedLepton", "GenVisTau"):
            m = a[pre + "_pt"][ev] > 10
            for le, lp in zip(a[pre + "_eta"][ev][m], a[pre + "_phi"][ev][m]):
                dphi = np.remainder(jp - lp + np.pi, 2 * np.pi) - np.pi
                ok &= (je - le) ** 2 + dphi ** 2 >= 0.4 ** 2
        out.append(ok)
    return np.concatenate(out) if out else np.array([], dtype=bool)


clean = lepton_clean()
base = (np.abs(eta) < 2.5) & (pt > 20) & (flat[P + "B"] >= 0) & (flat["Jet_btagUParTAK4B"] >= 0)
sel = base & clean
isb, isc, isl = sel & (hf == 5), sel & (hf == 4), sel & (hf == 0)
lep_like = sum(flat[P + "prob" + c] for c in ("ele", "mu", "tau", "tauele", "taumu"))
summary = {"file": path, "n_events": int(keep_ev.sum()), "n_events_excluded": int((~keep_ev).sum()),
           "n_jets_selected": int(sel.sum()),
           "n_b": int(isb.sum()), "n_c": int(isc.sum()), "n_light": int(isl.sum()),
           "lepton_cleaning": "jets with dR<0.4 to GenDressedLepton/GenVisTau (pt>10) removed",
           "n_light_removed_by_cleaning": int((base & ~clean & (hf == 0)).sum()),
           "frac_light_lepton_like_after_cleaning": float(np.mean(lep_like[isl] > 0.5)),
           "frac_light_lepton_like_before_cleaning": float(np.mean(lep_like[base & (hf == 0)] > 0.5))}


def roc(score, sig, bkg):
    thr = np.unique(np.quantile(score[sig | bkg], np.linspace(0, 1, 400)))
    es = np.array([(score[sig] > x).mean() for x in thr])
    eb = np.array([(score[bkg] > x).mean() for x in thr])
    return es, eb


def eff_at(es, eb, target):
    # signal efficiency at a background efficiency (mistag) of `target`
    o = np.argsort(eb)
    return float(np.interp(target, eb[o], es[o]))


def style(ax, title):
    ax.set_title(title, loc="left", fontsize=13, color=INK)
    ax.grid(True, color=GRID, linewidth=1)
    for s in ("top", "right"):
        ax.spines[s].set_visible(False)


# ---- figure 1: B discriminant per flavour
fig, axs = plt.subplots(1, 3, figsize=(15, 4.6), sharey=True)
bins = np.linspace(0, 1, 41)
for ax, (m, name) in zip(axs, [(isb, "b jets"), (isc, "c jets"), (isl, "light jets")]):
    ax.hist(flat[P + "B"][m], bins=bins, histtype="step", linewidth=2, color=V3, density=True, label="UParT v3proto B")
    ax.hist(flat["Jet_btagUParTAK4B"][m], bins=bins, histtype="step", linewidth=2, color=V2, density=True,
            label="UParT v2 B")
    ax.set_yscale("log")
    ax.set_xlabel("b-vs-all discriminant")
    style(ax, f"{name} ({int(m.sum())})")
axs[0].set_ylabel("normalised jets")
axs[0].legend(frameon=False, loc="upper center")
fig.suptitle("B discriminant by hadron flavour, ttbar dilepton (Summer24 MiniAODv6), |eta|<2.5, pt>20 GeV, lepton-cleaned",
             x=0.01, ha="left", fontsize=14, color=INK)
fig.tight_layout()
for ext in ("png", "pdf"):
    fig.savefig(os.path.join(outdir, f"fig_v4_B_by_flavour.{ext}"), dpi=200, bbox_inches="tight")
plt.close(fig)

# ---- figure 2: ROC curves
tasks = [("b vs light (udsg)", isb, isl, [(P + "B", "v3proto B", V3, "-"), (P + "BvsAll_kc0p05", "v3proto BvsAll kc=0.05", V3, "--"),
                                         (P + "BvsL", "v3proto BvsL", V3, ":"), ("Jet_btagUParTAK4B", "v2 B", V2, "-")]),
         ("b vs c", isb, isc, [(P + "BvsC", "v3proto BvsC", V3, "-"), (P + "B", "v3proto B", V3, "--"),
                               ("Jet_btagUParTAK4B", "v2 B", V2, "-")]),
         ("c vs light (udsg)", isc, isl, [(P + "CvL", "v3proto CvL", V3, "-"), ("Jet_btagUParTAK4CvL", "v2 CvL", V2, "-")])]
fig, axs = plt.subplots(1, 3, figsize=(15, 4.8))
summary["roc"] = {}
for ax, (title, s, b, curves) in zip(axs, tasks):
    summary["roc"][title] = {}
    for br_name, lab, col, ls in curves:
        sc = flat[br_name]
        es, eb = roc(sc, s, b)
        ax.plot(es, np.clip(eb, 1e-4, 1), color=col, linestyle=ls, linewidth=2, label=lab)
        summary["roc"][title][lab] = {f"eff_sig_at_bkg_{x:g}": eff_at(es, eb, x) for x in (0.1, 0.01, 0.001)}
    ax.set_yscale("log")
    ax.set_xlim(0.3, 1.0)
    ax.set_ylim(1e-3, 1)
    ax.set_xlabel("signal efficiency")
    ax.set_ylabel("background efficiency")
    ax.legend(frameon=False, loc="upper left", fontsize=11)
    style(ax, title)
fig.suptitle("v3proto vs UParT v2 in the same nanoAOD (ttbar dilepton, %d jets, gen-lepton/tau-cleaned)" % summary["n_jets_selected"],
             x=0.01, ha="left", fontsize=14, color=INK)
fig.tight_layout()
for ext in ("png", "pdf"):
    fig.savefig(os.path.join(outdir, f"fig_v4_roc.{ext}"), dpi=200, bbox_inches="tight")
plt.close(fig)

# ---- D1 alternatives: b efficiency at fixed background, cleaned and uncleaned samples
pr = {c: flat[P + "prob" + c] for c in ("b", "c", "uds", "g")}
alts = {"B = b/(b+c+uds+g) [current]": flat[P + "B"], "P(b) = b/(all classes)": pr["b"],
        "kc0.05, leptons in denominator": pr["b"] / (pr["b"] + 0.05 * pr["c"] + 0.95 * (pr["uds"] + pr["g"]) + lep_like),
        "BvsAll_kc0p05 [current]": flat[P + "BvsAll_kc0p05"], "BvsL [current]": flat[P + "BvsL"],
        "v2 B": flat["Jet_btagUParTAK4B"]}


def eff_fixed_bkg(sc, sg, bk, x):
    thr = np.quantile(sc[bk], 1 - x)
    return float((sc[sg] > thr).mean())


summary["d1_alternatives"] = {}
for name, m in (("lepton-cleaned", sel), ("all jets", base)):
    summary["d1_alternatives"][name] = {}
    for task, sg, bk in (("b vs light", m & (hf == 5), m & (hf == 0)), ("b vs c", m & (hf == 5), m & (hf == 4))):
        summary["d1_alternatives"][name][task] = {k: {f"eff_at_{x:g}": eff_fixed_bkg(v, sg, bk, x) for x in (0.1, 0.01, 0.001)}
                                                  for k, v in alts.items()}

# ---- spikes: fraction of jets at exactly 0 / 1 among valid v3proto values
summary["spikes"] = {}
for k in (P + "B", P + "BvsL", P + "BvsC", P + "CvL", P + "CvB", P + "BvsAll_kc0p05"):
    v = flat[k][sel]
    summary["spikes"][k] = {"frac_eq_0": float(np.mean(v == 0)), "frac_eq_1": float(np.mean(v == 1)),
                            "frac_eq_minus1": float(np.mean(v == -1))}

# ---- regression: response of the regressed raw pt vs the gen-jet pt
gidx = a["Jet_genJetIdx"]
resp_v3, resp_jec = [], []
for ev in range(len(gidx)):
    for j, g in enumerate(gidx[ev]):
        if g < 0 or g >= len(a["GenJet_pt"][ev]):
            continue
        if not (abs(a["Jet_eta"][ev][j]) < 2.5 and a["Jet_pt"][ev][j] > 20):
            continue
        corr = a[P + "RegPtRawCorr"][ev][j]
        if corr <= 0:
            continue
        raw = a["Jet_pt"][ev][j] * (1 - a["Jet_rawFactor"][ev][j])
        resp_v3.append(raw * corr / a["GenJet_pt"][ev][g])
        resp_jec.append(a["Jet_pt"][ev][j] / a["GenJet_pt"][ev][g])
resp_v3, resp_jec = np.array(resp_v3), np.array(resp_jec)


def iqr_half(x):
    q16, q50, q84 = np.quantile(x, [0.16, 0.5, 0.84])
    return float(q50), float((q84 - q16) / 2)


summary["regression"] = {"n_matched": int(len(resp_v3)),
                         "v3proto_median_response": iqr_half(resp_v3)[0], "v3proto_half_q16q84": iqr_half(resp_v3)[1],
                         "jec_median_response": iqr_half(resp_jec)[0], "jec_half_q16q84": iqr_half(resp_jec)[1]}
fig, ax = plt.subplots(figsize=(7.5, 4.6))
bins = np.linspace(0.4, 1.6, 61)
ax.hist(resp_v3, bins=bins, histtype="step", linewidth=2, color=V3, density=True,
        label="raw pt x v3proto RegPtRawCorr")
ax.hist(resp_jec, bins=bins, histtype="step", linewidth=2, color="#52514e", density=True, label="nano Jet_pt (JEC)")
ax.set_xlabel("p_T / p_T(gen jet)")
ax.set_ylabel("normalised jets")
ax.legend(frameon=False, loc="upper left")
style(ax, "Jet pt response, gen-matched jets (%d)" % len(resp_v3))
fig.tight_layout()
for ext in ("png", "pdf"):
    fig.savefig(os.path.join(outdir, f"fig_v4_regression_response.{ext}"), dpi=200, bbox_inches="tight")
plt.close(fig)

json.dump(summary, open(summ_path, "w"), indent=1)
print(json.dumps(summary, indent=1))
