# UParT AK4 v3 prototype (`v3proto`) in CMSSW

Status: **prototype, phases 1-6 done (producers, nanoAOD variables, validation V0-V5), plus optional per-event batching (phase 7, validated in the standalone JetTags test only).** Part A says how to use it and what was validated; Part B is the input specification (how every model input is built from MiniAOD).

The model is the b-hive export `ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det` (config `UParT_v3_run3_merged_fullsplit`, 1B training set):
- Model file: `/eos/cms/store/group/phys_btag/ParticleEdge/UParTv3/b-hive/ONNX/models/UParT_v3_run3_merged_fullsplit/1B_small/fs_mdn_det/ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det/epochs_10/nominal/model.onnx` (opset 18, fp32).
- Machine-readable input/output contract: `io_spec.json` in the same directory (checkpoint sha256 `acb9fb7a…3d2d`).

**Rule.** The training code is the specification. Every input must reproduce what the DeepNtuplizer wrote into the training ntuples, bit for bit where possible. The CMSSW UParT v2 converters are a *pattern* for the module structure, not for the feature definitions. The last column of the tables says where they agree.

---

# Part A. Using UParT v3proto

## A1. Quick start (colleagues)

```bash
cmsrel CMSSW_15_0_2 && cd CMSSW_15_0_2/src && cmsenv
git cms-init
git cms-checkout-topic AlexDeMoor:UParT_v3_proto_15_0_2
scram b -j 8
# model file (63 MB, not in cms-data yet): put it in the local external data area, which is on CMSSW_SEARCH_PATH
D=$CMSSW_BASE/external/$SCRAM_ARCH/data/RecoBTag/Combined/data/UParTAK4/PUPPI/V02proto
mkdir -p $D
cp /eos/cms/store/group/phys_btag/ParticleEdge/UParTv3/b-hive/ONNX/models/UParT_v3_run3_merged_fullsplit/1B_small/fs_mdn_det/ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det/epochs_10/nominal/model.onnx $D/UParTAK4_v3proto.onnx
sha256sum $D/UParTAK4_v3proto.onnx   # 206101634e436c6e797fe7f160417677c5ac52489dee7e4d660ce752cbcf0ab4
```

- The file must be a **copy**, not a symlink, and must sit under `$CMSSW_BASE`. `edm::FileInPath` rejects symlinked files, and for search-path entries outside `CMSSW_BASE`/`CMSSW_RELEASE_BASE`/`CMSSW_DATA_PATH` its parent-directory walk never terminates (the job hangs in `FileInPath::initialize_`).
- `git cms-checkout-topic` brings in the modified packages: `DataFormats/BTauReco`, `RecoBTag/FeatureTools` and `RecoBTag/ONNXRuntime`.

**nanoAOD with v3proto** (Summer24 MiniAODv6 example, the command used for the validation):

```bash
cmsDriver.py nano --mc --eventcontent NANOAODSIM --datatier NANOAODSIM --step NANO \
  --conditions 150X_mcRun3_2024_realistic_v2 --era Run3_2024 \
  --filein file:ttdilep.root --fileout file:nano_v3proto.root -n 10 --nThreads 1 \
  --customise RecoBTag/ONNXRuntime/UParTAK4v3protoNano_cff.nanoAOD_addUParTAK4v3proto
```

Without the customisation, nano is unchanged.

## A2. What runs

| module (label) | type | file | role |
|---|---|---|---|
| `patJetCorrFactorsUParTAK4v3protoRaw`, `updatedPatJetsUParTAK4v3protoRaw` | `JetCorrFactorsProducer`, `PATJetUpdater` | `RecoBTag/ONNXRuntime/python/pfUnifiedParticleTransformerAK4v3proto_cff.py` | `slimmedJetsPuppi` with the JEC undone, exactly as `updateJetCollection` prepares jets for UParT v2 |
| `pfUnifiedParticleTransformerAK4v3protoTagInfos` | `UnifiedParticleTransformerAK4v3protoTagInfoProducer` | `RecoBTag/FeatureTools/plugins/` | builds the six input blocks per jet (port of DeepNtuplizer `12636f3`, Part B) |
| `pfUnifiedParticleTransformerAK4v3protoJetTags` | `UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer` | `RecoBTag/ONNXRuntime/plugins/` | runs the model (one call per jet by default; optional per-event buckets with `max_batch_size`) and publishes `JetTagCollection`s |
| `pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags` | `BTagProbabilityToDiscriminator` | `RecoBTag/ONNXRuntime/python/pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags_cfi.py` | ratio meta-taggers |
| (validation only) `UnifiedParticleTransformerAK4v3protoInputDumper` | `one::EDAnalyzer` | `RecoBTag/FeatureTools/plugins/` | flat TTree of all inputs (ntuple branch names) and optional scores, per jet |
| (optional) `patJetCorrFactorsUParTAK4v3protoTrainingJEC`, `updatedPatJetsUParTAK4v3protoTrainingJEC` | `JetCorrFactorsProducer`, `PATJetUpdater` (unsorted) | `pfUnifiedParticleTransformerAK4v3proto_cff.py` | training-ntuple JEC jets, index-aligned with the raw jets; used as TagInfo `feature_jets` by `switchToTrainingJEC` |

**Helpers** (`RecoBTag/FeatureTools`, namespace `btagbtvdeep::v3proto`):
- `UParTAK4v3protoHelpers`: `catchInfs`, `sortingClass`, vertex distances, SV ΔR/distance, `pdgID` category;
- `UParTAK4v3protoTrackInfoBuilder`, `UParTAK4v3protoTrackPairInfoBuilder`, `UParTAK4v3protoChargedCandidateCollector`: verbatim ports;
- `UParTAK4v3protoFeatureBuilder`: the per-block fill code, citing the DeepNtuplizer line of every value.

**Feature order** is never typed by hand. `DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h` (C++) and `RecoBTag/ONNXRuntime/python/UParTAK4v3protoModelSpec.py` (python, output classes) are generated from the model's `io_spec.json` by `RecoBTag/FeatureTools/test/UParTAK4v3proto/generate_feature_index.py`. Re-run it for a new export.

**Data format.** `reco::UnifiedParticleTransformerAK4v3protoTagInfo` = `FeaturesTagInfo<btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures>`. Each block is a row-major `std::vector<float>` (rows × features) with its row count, truncated to the trained maxima 32/20/6/6/300. An empty block has 0 rows; the ONNX producer supplies the single zero row the model needs. There are diagnostic counters before truncation and a non-finite counter.

**Jet handling (as UParT v2).**
- `min_jet_pt` defaults to 0 and `max_jet_eta` to 2.5; outside them `is_filled = false` and every output is −1.
- Events without a primary vertex give an empty collection.
- Non-finite values that survive the DeepNtuplizer guards are set to 0 and counted.

## A3. Published quantities

**JetTags** (`pfUnifiedParticleTransformerAK4v3protoJetTags:<instance>`):
- `probb probc probuds probg probele probmu probtau probtauele probtaumu`: `flavour_probs`, already softmax-normalised.
- `chargeIs<Class>`: the 41 `charge_probs` classes. The name is the `io_spec.json` class with `_` removed, e.g. `chargeIsBplus`, `chargeIsTaup1h0p`, `chargeIsGcharge`.
- `ptcorr ptreslow ptreshigh` = `exp(regr_jet_polar[0][median, q16, q84])`, the pt correction relative to the raw jet.
- `taupi0` = `tau_pi0_prob`.
- `BvsAllkc0p05` = `P(b) / (P(b) + 0.05 P(c) + 0.95 P(uds+g))`. This is the bounded form; it is a monotonic function of the b-hive "kc" discriminant, so the working points and ROC curves are the same.

**Discriminators** (`pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags:<name>`), plain ratios as in v2:
- `BvsAll` = b/(b+c+uds+g); leptons and taus are excluded, as in v2 `btagUParTAK4B`.
- `BvsL`, `BvsC`, `CvsL`, `CvsB`, `QvsG`.
- `TauVsJet` = τh/(τh+b+c+uds+g), `TauVsEle`, `TauVsMu`.

## A4. nanoAOD variables (`Jet_btagUParT_v3proto_AK4*`, customisation only)

| variable | content | precision |
|---|---|---|
| `B` | `BvsAll` = b/(b+c+uds+g) | 12 |
| `BvsL`, `BvsC`, `CvL`, `CvB`, `QvG`, `TauVJet`, `TauVEle`, `TauVMu` | ratio taggers above | 12 |
| `BvsAll_kc0p05` | b/(b + 0.05 c + 0.95 (uds+g)) | 12 |
| `probb`, `probc`, `probuds`, `probg`, `probele`, `probmu`, `probtau`, `probtauele`, `probtaumu` | raw flavour probabilities | 12 |
| `Charge_<class>` (41) | jet-charge / tau decay-mode class probabilities, e.g. `Charge_isBplus`, `Charge_isTaup1h0p`, `Charge_isG` | 12 |
| `ChargeB_sum`, `ChargeC_sum` | total probability of the 7 b- (c-)hadron charge classes (`isBplus`, `isBminus`, `isB0`, `isB0bar`, `isBBplus2`, `isBBminus2`, `isBB0`; same for C) | 12 |
| `ChargeB_BplusVsBminus`, `ChargeB_B0VsB0bar`, `ChargeB_BBplus2VsBBminus2` (and `ChargeC_` analogues) | charge ratio within each class pair, e.g. P(B⁺)/(P(B⁺)+P(B⁻)) | 12 |
| `ChargeB_posVsNeg`, `ChargeC_posVsNeg` | (P(+)+P(++2)) / (P(+)+P(++2)+P(−)+P(−−2)) per family | 12 |
| `RegPtRawCorr` | pt correction w.r.t. the raw pt, exp(median) | 10 |
| `RegPtRawRes` | ½(exp(q84) − exp(q16)), the v2 resolution convention | 10 |
| `TauPi0` | P(τh has a π⁰) | 10 |

- Every variable is −1 for jets without a prediction (|η| > 2.5, or no primary vertex).
- The doc strings state the training domain: raw pt 10–937 GeV, |η| < 2.5.
- The jets outside that window but inside |η| < 2.5 (pt < 10 GeV) are evaluated, as v2 does; they are outside the training domain.

**Wiring.** As `nanoAOD_addDeepInfoAK4` does for UParT v2/V1, nano's jet chain is pointed at the collection the tagger ran on (`jetPuppiCorrFactorsNano.src`, `updatedJetsPuppi.jetSource` = the raw-jet updater). `updatedJetsPuppi` then attaches the v3proto JetTags and re-applies the nano JEC. No `PhysicsTools/PatAlgos` or `PhysicsTools/NanoAOD` change is needed.

## A5. Validation (all on `ttdilep.root`: a ttbar dilepton Summer24 MiniAODv6 file per its provenance, 44,220 events)

Outputs, logs and JSON summaries are in `/eos/user/a/ademoor/UParT_v3_proto/validation/phase{3,4,5,6}/`. A check that did not run is marked **not run**.

| step | what | result |
|---|---|---|
| V0 (TagInfo) | build + 10 and 500 events, invariants on the dump (`check_dump_invariants.py`) | **pass**: no exception, clamp ranges, sort orders, pair counts, `v0_pdgId` rule, lost-track constants, 0 non-finite values |
| V0 (nano) | 10-event nano with the customisation, both jet modes | **pass**: 73 new branches; −1 exactly outside \|η\|<2.5, ≥0 inside; Σ flavour probs = 1 within nano precision. **All 2,007 default nano branches bit-identical** to the default nano |
| V1 model closure | `test_vectors.npz` (21 cases incl. a batch of 20) through CMSSW `ONNXRuntime` (`testModelClosure_cfg.py`) | **pass**: all 12 outputs within 1e-5 abs + 1e-4 rel (worst `regr_jet` at 0.46 of the tolerance); probability sums 1 within 1.3e-7 |
| producer check | CMSSW JetTags vs python onnxruntime 1.20.1 on the same tensors (`check_scores_vs_python_ort.py`) | **pass**: all 64 published JetTag values, worst \|Δ\| 2.4e-7 (700 jets) / 4.8e-7 (3,378 jets, training-JEC); unfilled jets −1 |
| V2 input closure | production DeepNtuplizer driver (`UParTv3_1B/DeepNtuplizer.py`) run with the current CMSSW_16_0_9 build of the reference area (built 2026-11-17 from branch `C2_ntupler` with uncommitted label-only edits; by source feature-equivalent to `12636f3`, which the bit-exact result confirms) vs the CMSSW dump, 500 events, 2,916 jets joined on (event, raw pt, η) (`compare_inputs_v2.py`) | **training-JEC jets: bit-for-bit** (151/151 features, 3.7 M values, every block identical in order). **Raw jets (v2-like default):** row counts and slot order identical in every block; 127/151 features bit-identical; all but one within 1e-5 relative in ≥ 99.9% of rows; `Cpfcan_BtagPf_trackDecayLen` within 1e-5 in only 77% of rows (median deviation µm-level, max 17 cm), concentrated at track–jet ΔR < 0.03 where the closest-approach-to-jet-axis computation is ill-conditioned |
| V3 score closure | python ORT on the ntuple inputs vs on the CMSSW inputs, same jets (`compare_scores_v3.py`), plus nano = producer (`check_nano_mapping.py`) | **training-JEC jets: identical scores** (0 difference, 2,916 jets). **Raw jets:** 99.5% of jets within 1e-4 on BvsAll; tails p99 2e-5, p99.9 7e-4, max 6.5e-3 (BvsAll), 7.4e-3 (CvsB), 1.3e-2 (one charge class). Nano branches equal the producer scores within the nano mantissa (73 branches, 80 jets, worst 0.24 of the tolerance), both modes |
| V4 physics sanity | customised nano, 10,000 events, 4 threads; jets with \|η\|<2.5, pt>20 GeV, **gen-lepton/τ-cleaned** (no GenDressedLepton or GenVisTau with pt>10 within ΔR<0.4): 15,356 b, 4,620 c, 21,325 light (`physics_sanity_v4.py`) | no spikes at 0/1/−1. b-eff at 1% light mistag: v3proto `B` 0.842, `BvsAll_kc0p05` 0.886, `BvsL` 0.901, P(b) 0.844 vs v2 `B` 0.837. b vs c at 1%: v3proto `B` 0.718 vs v2 0.692. c vs light at 1%: `CvL` 0.474 vs v2 0.433. pt regression: raw pt × `RegPtRawCorr` / gen pt has median 1.016, half-width (q84−q16)/2 0.116, against nano JEC 1.055 / 0.170. **Without lepton cleaning** 24% of the hadronFlavour-0 jets are prompt leptons/τ (P(lep+τ)>0.5, 1.3% after cleaning). The v2-style `B` (and `BvsAll_kc0p05`), whose denominators exclude the lepton classes, then give them high values: `B` 0.741 vs v2 0.777. Including the lepton/τ classes in the denominator recovers it (P(b) 0.841, kc 0.05 0.883) at no cost on cleaned jets (0.844, 0.885). The sample shares no event with the two TTto2L2Nu 1B training samples (event-number and jet-level check). The 10k nano was produced before the final formatting/clang-tidy changes; the final build reproduces its v3proto branches exactly |
| V5 timing | `testTiming_cfg.py`: v3proto and UParT v2 (re-run via `updateJetCollection`) in one job, 1 thread, 500 events (6.8 filled jets/event), loaded node | v3proto JetTags 78.3 ms/event (11.6 ms/jet), TagInfos 1.8 ms/event; v2 JetTags 25.5, TagInfos 1.1 ms/event. **ONNX ratio v3proto/v2 = 3.07** (total 3.00). `max_batch_size=16`: 73.8 ms/event (−6%), scores equal to per-jet within 2.6e-6 |
| threads | the 10k nano ran on 4 threads (`compare_nano_files.py`) | v3proto branches identical to the 1-thread nano (final build) on the common events |

**Jet input: raw (default) vs training JEC.** The training ntuples were made from JEC-corrected jets. The track IP, jet-distance, decay-length and pair features use the jet direction as a float vector built from the corrected momentum (Part B §6.1).
- Running exactly like UParT v2 (jets with the JEC undone, the default) changes those features in the last bits, and `trackDecayLen` more.
- `switchToTrainingJEC(process)` / `nanoAOD_addUParTAK4v3protoTrainingJEC` compute the features from the training-JEC jets instead. The TagInfos stay keyed to the raw jets, so nano is otherwise identical. Inputs and scores then reproduce the training ntuple exactly.

**How to rerun.** The commands are in the headers of the scripts in `RecoBTag/FeatureTools/test/UParTAK4v3proto/` and `RecoBTag/ONNXRuntime/test/UParTAK4v3proto/`:
- V1: `testModelClosure_cfg.py`;
- dumps: `testUParTAK4v3protoTagInfos_cfg.py`, `testUParTAK4v3protoJetTags_cfg.py`;
- the comparisons, run in the CMSSW_16_0_9 environment for the RNTuple ntuples: `compare_inputs_v2.py`, `compare_scores_v3.py`;
- V5: `testTiming_cfg.py` + `parse_timing_v5.py`;
- V4: `physics_sanity_v4.py`;
- nano wiring: `check_nano_mapping.py` (nano branches = producer scores), `compare_nano_files.py` (e.g. 4 threads vs 1 thread).


## A6. Decisions taken in the prototype (to review)

Taken by following UParT v2 where the specification left a choice open.

| topic | choice | alternative |
|---|---|---|
| tagger jets | v2-like: jets with the JEC undone (default) | `switchToTrainingJEC` / `nanoAOD_addUParTAK4v3protoTrainingJEC`: bit-exact inputs |
| `...B` (D1) | `BvsAll` = b/(b+c+uds+g), leptons and taus excluded as v2 `btagUParTAK4B` (and b-hive `bvsall`) | include e/μ/τ in "all", e.g. `B` = P(b): same performance on lepton-cleaned jets, but robust against prompt-lepton/τ jets, which the current formula scores high (V4) |
| `...BvsAll_kc0p05` (D1) | bounded b/(b + 0.05c + 0.95(uds+g)), computed in the JetTags producer | b-hive unbounded b/(0.05c + 0.95(uds+g)): a monotonic transform, same working points |
| jet charge (D2) | all 41 class probabilities (`Charge_<class>`), plus derived b- and c-hadron variables (family sums, charge ratios per pair, positive vs negative per family); all precision 12 | τ⁺ vs τ⁻ or other derived discriminants |
| regression (D3) | `RegPtRawCorr` = exp(median), `RegPtRawRes` = ½(exp(q84)−exp(q16)) (v2 convention), `TauPi0` | energy / lepton / τ regressions are available as graph outputs, not published |
| scope (D4) | customisation only; no extra flag for jets outside the training window (doc strings state it) | add to the default `jetPuppiTable`; add a flag |
| extra meta-taggers | `CvL`, `CvB`, `QvG`, `TauVJet`, `TauVEle`, `TauVMu` (v2 set) | — |
| naming | every variable under `Jet_btagUParT_v3proto_AK4*`, including the regression (v2 uses `UParTAK4Reg*` without `btag`) | — |
| nano wiring | `jetPuppiCorrFactorsNano.src` / `updatedJetsPuppi.jetSource` pointed at the tagger jets, as `nanoAOD_addDeepInfoAK4` does; no `PhysicsTools/PatAlgos` change | `updateJetCollection` route (needs `bTagging_cff`/`jetTools` registration) |
| model file | `FileInPath` `RecoBTag/Combined/data/UParTAK4/PUPPI/V02proto/UParTAK4_v3proto.onnx`, provided in `$CMSSW_BASE/external/$SCRAM_ARCH/data` | cms-data PR (only on request) |
| input dumper | `plugins/` (validation only, not in any production sequence) | move to a `test/` library |
| batching | per-jet `run()` (v2 pattern) by default | `max_batch_size` > 1: jets of an event sorted by size and evaluated in zero-padded buckets. Measured −6% on ttbar with 16 jets per call; scores equal to per-jet within 2.6e-6 |

**Wiring limit.** `nanoAOD_customizeCommon` runs after this customisation. In an era where it re-runs UParT for PUPPI jets (`nanoAOD_addUnifiedParTAK4Tag_switch`, False in every 15_0_2 era), it would re-point `updatedJetsPuppi.jetSource` and drop the v3proto discriminators. Run v3proto and the v2 re-run in separate jobs, or merge the two wirings.

**Release (D5).** Developed and validated in CMSSW_15_0_2. A forward port to master was not attempted.

---

# Part B. Input specification

## 1. Production pin (what "the training code" means)

| item | value | evidence |
|---|---|---|
| DeepNtuplizer commit | **`12636f3`** (gitlab `cms-btv/DeepNTuples`, branch `miniaod_inputs_2025`) | HEAD at submission (reflog); no code commit until 2026-11-17 |
| release / arch | CMSSW_16_0_9, `el9_amd64_gcc13` | `batchscript.sh` of all 584 samples; job stdout |
| driver | `DeepNtuplizer/UParTv3_1B/DeepNtuplizer.py` | `condor.sub` of all 584 samples; only `gluonReduction` and the event window vary |
| production | `/eos/cms/store/group/phys_btag/ParticleEdge/Edge_dataset/MC/Thu_235550_UParTv3_1B/`, submitted 2026-09-24 23:55 | |
| campaign | RunIII2024Summer24 MiniAODv6, GT `150X_mcRun3_2024_realistic_v2` | driver and input dataset names |

**Caveat.** No commit hash is recorded in the job files. That the jobs ran a build of exactly `12636f3` is inferred: HEAD was `12636f3` from submission until 2026-11-17 (reflog), but uncommitted edits at build time cannot be ruled out. The input closure (V2) is the real test.

The later commit `5dea3bd` (C2 PUPPI weight source) is inert with the production setting `puppiWeights=''`. The production ntuples have no `*_puppiwStored` fields, so they predate it. **The training used the stored MiniAOD PUPPI weights; the C2 retune is not involved.**

All `file:line` references below are at `12636f3` (`git show 12636f3:DeepNtuplizer/<path>`). Files are in `DeepNtuplizer/src/` unless noted.

---

## 2. Event-level inputs

| input | value (production) | used by |
|---|---|---|
| jets | `slimmedJetsPuppi` → `updateJetCollection(labelName='DeepFlavour', jetCorrections=('AK4PFPuppi', ['L1FastJet','L2Relative','L3Absolute'], 'None'))` → `selectedUpdatedPatJetsDeepFlavour` | everything. The jet 4-vector input is `correctedJet("Uncorrected")`, but the **corrected** momentum enters the track builders as a direction (§6.1). |
| primary vertex | `offlineSlimmedPrimaryVertices`, PV = `at(0)`; events without a PV are skipped (`DeepNtuplizer.cc:281`) | IPs, SV/V0 distances, pairs |
| secondary vertices | `slimmedSecondaryVertices` (cfi `secVertices`) | SV block; `Cpfcan/Npfcan_drminsv`, `Cpfcan_distminsv(2)` and `Cpfcan_matchedToSV` (all SVs of the event); `v0_matchedToSV` (SVs within 0.4 of the jet) |
| V0s | `slimmedKshortVertices` then `slimmedLambdaVertices`, concatenated in this order (`DeepNtuplizer.cc:286-290`) | `lt` model input |
| lost tracks | `lostTracks` (merged into the charged list) | `cpf`, `pair` |
| taus | `slimmedTaus`, pt ≥ 5, \|η\| ≤ 2.5, all `signalCands()` | `*_tau_signal` |
| PUPPI | `PackedCandidate::puppiWeight()` / `puppiWeightNoLep()` as stored | `*_puppiw`, `*_puppiwNoLep` |
| ES | `TransientTrackRecord` / `TransientTrackBuilder` | IPs, SV distance, pairs |
| `LooseSVs` | set in the driver, **never read** by the plugin | nothing |

Module parameters (cfi defaults, not overridden): `jetR=0.4`, `minCandidatePt=0.1`, `includeLostTracksInCpf=True`, `maxLTDeltaR=0.2`, `maxLTPtErrOverJetPt=0.1`, `maxChargedDxy=30`, `maxChargedDz=30`, `useOffsets=True`, `runLTModule=False`.

---

## 3. Encoding helpers (`DeepNtuplizer/interface/ntuple_content.h:92-111`, `useoffsets=true` in `ntuple_content.cc:13`)

```cpp
catchInfs(in, r)                      : NaN or ±inf or |in|>1e32  -> r ; else in
catchInfsAndBound(in, r, lo, hi, off) : x = catchInfs(in, r);
                                        if (x+off < lo) return lo;  if (x+off > hi) return hi;
                                        return x + off;            // useoffsets == true
```

- The bounds are returned without the offset. Many stored features are therefore **shifted and clamped**: for example `Cpfcan_ptrel = clamp(pt/jet_uncorr_pt − 1, −1, 0)` and `Cpfcan_etarel = clamp(|Δη| − 0.5, −2, 0)`.
- `btagbtvdeep::catch_infs_and_bound` (`RecoBTag/FeatureTools/src/deep_helpers.cc:43-57`, `use_offsets=true` by default) has the same logic; only its NaN test is written differently (`edm::isNotFinite`). The port nevertheless copies the DeepNtuplizer helpers verbatim.
- Several features are stored **raw**, without `catchInfs`: the "raw" rows in the tables (e.g. `Cpfcan_dz`, `sv_enratio`, `v0_enratio`, `Cpfcan_distminsv`, every pair feature except `pair_pca_significance`).

---

## 4. Per-block selection, sorting and truncation

**Model caps.** The ntuple caps are 40 cpf / 40 npf / 10 sv / 10 v0 / 300 pairs. b-hive kept the **first** 32 / 20 / 6 / 6 / 300 rows of the stored order. An empty block is one all-zero row. Padding is E = 0.

### cpf: the unified charged list (`ChargedCandidateCollector.cc:30-99`)
1. **Jet daughters**, in daughter order. Keep if the daughter is a `pat::PackedCandidate` with `pt ≥ 0.1`, `charge ≠ 0`, `|dxy| < 30` and `|dz| < 30`.
2. **Then `lostTracks`**, in collection order. Keep if `ΔR(track, jet) < 0.2`, it is a PackedCandidate, `pt ≥ 0.1`, `|dxy| < 30`, `|dz| < 30`, (if it has track details) `ptError ≤ 0.1·jet_uncorr_pt`, and `charge ≠ 0`.
   - The cuts are held as **`float`** (`ChargedCandidateCollector.h:33-42`): `0.1f`, `0.2f`, `30.f`. The port must keep these types.
3. **One joint `std::sort`** with `compareByABCInv` on `sortingClass(index, Sip2dSig, −mindrsv, pt/jet_uncorr_pt)`, all keys `float` (`sorting_modules.h:65-107`).
   - The order is descending A, then B, then C. Non-finite keys sort lowest.
   - `Sip2dSig` comes from `TrackInfoBuilder` with the stale-track fix, and is 0 for candidates without track details.
   - `mindrsv` = min ΔR to any `slimmedSecondaryVertices` entry, starting from 0.4 (`ChargedCandidateCollector.cc:17-28`).
4. The rank is the cpf slot and the pair seed index. `Cpfcan_isLostTrack` flags merged lost tracks.

*v2 difference.* v2 has no lost-track merge (lost tracks are a separate block: ΔR < 0.2, pt ≥ 1, at most 5) and no |dxy|/|dz| cut. Its third sort key is pt/**`jet.pt()`** (corrected).

### npf (`ntuple_pfCands.cc:374-388, 571-631`)
- Keep jet daughters with `pt ≥ 0.1` and `charge == 0`. The cut is `float min_candidate_pt_` (`ntuple_pfCands.h:57`); the jet radius is `float jetradius_ = 0.4` (`:56`).
- `std::sort` with `compareByABCInv` on `(daughter index, −1, −mindrsv, pt/jet_uncorr_pt)`. The first key is constant, so the order is by `−mindrsv`, then by pt fraction.
- Rank via `invertSortingVector`; ranks ≥ 40 are dropped.

*v2 difference.* The third sort key is pt/`jet.pt()` (corrected). The order is unchanged because the denominator is common to all candidates.

### vtx (`ntuple_SV.cc:115-164`)
- **The whole event's `slimmedSecondaryVertices` is copied and `std::sort`ed for every jet** with `compareDxyDxyErr`: descending `catchInfs(float dxy / float dxyErr, 0)`, using `VertexDistanceXY` to the PV.
- Then a vertex is skipped if `deltaR(sv, jet) > 0.4`; the first 10 kept vertices are stored.
- Sort before cut: tie order can depend on vertices outside the jet. Port this structure exactly; do not pre-filter.

*v2 difference.* Same comparator and the same full-collection sort. The cut is `deltaR2(sv, jet.momentum().Unit()) > R²`, which equals ΔR > 0.4 up to rounding at the boundary. There is no cap of 10 in the TagInfo.

### lt = V0 block (`ntuple_V0.cc:119-236`)
- Same structure as vtx, on the merged K0s+Λ list: full-collection sort with the same comparator, `ΔR ≤ 0.4`, first 10.
- `v0_pdgId` is derived (`V0.cc:48-50, 224-225`). `v0_ksLambdaOverlap` uses the full merged list of the event (`V0.cc:144-148, 232`). There is no deduplication.

### pair (`ntuple_pairwise.cc:129-248`, `TrackPairInfoBuilder.cc:77-181`)
- Seeds are the first `ns = min(n, 25)` entries of the **same unified charged list** (lost tracks included). Loop `i` outer over `[0, ns)`, `j < i` inner, so row `k = i(i−1)/2 + j`.
- One transient track is built per seed that has track details (`pairwise.cc:157-165`).
- A pair with a leg lacking track details gets an all-zero row with `pair_valid = 0`. So does a failed `TwoTrackMinimumDistance::calculate()`, through the fresh zero-initialised builder.
- **Leg roles:** `buildTrackPairInfo(it = seed i, tt = seed j)`. The "Seed" getters refer to leg **i**, the "Track" getters to leg **j**. Hence `pair_dotprod1` = leg j, `pair_dotprod2` = leg i, `pair_pca_dist1` = leg i, `pair_pca_dist2` = leg j.
- If `ns ≤ 1` the model gets one zero row.

v2 has no V0 block and no pair block.

---

## 5. Input feature tables

Columns:
- **source** is the assignment line at `12636f3`. Two numbers mean if/else branches.
- **stored expression** is the verbatim right-hand side.
- **encoding** is derived mechanically from the `catchInfs`/`catchInfsAndBound` arguments (`x−off` means the stored value is shifted by the offset).
- **CMSSW UParT v2** compares with `RecoBTag/FeatureTools` in CMSSW_15_0_2: `UnifiedParticleTransformerAK4TagInfoProducer.cc` and the `ChargedCandidateConverter`, `NeutralCandidateConverter`, `SecondaryVertexConverter`, `TrackInfoBuilder` and `deep_helpers` it calls.

Common notation:
- `jet_uncorr_pt/e` = `jet.correctedJet("Uncorrected").pt()/energy()`, as `float`.
- `jetDir` = `jet.momentum().Unit()`.
- The track builders get `GlobalVector(jet.px(), jet.py(), jet.pz())`, i.e. the corrected momentum, in float.

#### `jet` input: shape ['batch', 4], 4 features, trained max rows None

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `jet_pt` | ntuple_JetInfo.cc:588 | `jet.correctedJet("Uncorrected").pt()` | - | raw | jet (training: selectedUpdatedPatJetsDeepFlavour = slimmedJetsPuppi + JEC update) | correctedJet("Uncorrected").pt() | no jet input in v2 |
| 1 | `jet_eta` | ntuple_JetInfo.cc:589 | `jet.correctedJet("Uncorrected").eta()` | - | raw | jet | correctedJet("Uncorrected").eta() | no jet input in v2 |
| 2 | `jet_phi` | ntuple_JetInfo.cc:590 | `jet.correctedJet("Uncorrected").phi()` | - | raw | jet | correctedJet("Uncorrected").phi() | no jet input in v2 |
| 3 | `jet_energy` | ntuple_JetInfo.cc:592 | `jet.correctedJet("Uncorrected").energy()` | - | raw | jet | correctedJet("Uncorrected").energy() | no jet input in v2 |

#### `cpf` input: shape ['batch', 'n_cpf', 64], 64 features, trained max rows 32

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `Cpfcan_pt` | ntuple_pfCands.cc:404 | `PackedCandidate_->pt()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | pt() | identical |
| 1 | `Cpfcan_BtagPf_trackEtaRel` | ntuple_pfCands.cc:478 | `catchInfsAndBound(trackinfo.getTrackEtaRel(), 0,-5,15)` | no details: candidate momentum | inf/NaN->0; clamp [-5, 15] | packedPFCandidates (jet daughter) or lostTracks (merged) | etaRel(jetDir, p_trk); TrackInfoBuilder.cc:60 (details) / :27 (no details) | identical (same clamp, same builder formula) |
| 2 | `Cpfcan_BtagPf_trackPtRel` | ntuple_pfCands.cc:479 | `catchInfsAndBound(trackinfo.getTrackPtRel(), 0,-1,4)` | no details: candidate momentum | inf/NaN->0; clamp [-1, 4] | packedPFCandidates (jet daughter) or lostTracks (merged) | p_trk.Perp(jetDir); TrackInfoBuilder.cc:61 (details) / :28 (no details) | identical |
| 3 | `Cpfcan_BtagPf_trackPPar` | ntuple_pfCands.cc:480 | `catchInfsAndBound(trackinfo.getTrackPPar(), 0,-1e5,1e5 )` | no details: candidate momentum | inf/NaN->0; clamp [-1e5, 1e5] | packedPFCandidates (jet daughter) or lostTracks (merged) | jetDir.Dot(p_trk); TrackInfoBuilder.cc:62 (details) / :29 (no details) | identical |
| 4 | `Cpfcan_BtagPf_trackDeltaR` | ntuple_pfCands.cc:481 | `catchInfsAndBound(trackinfo.getTrackDeltaR(), 0,-5,5 )` | no details: candidate momentum | inf/NaN->0; clamp [-5, 5] | packedPFCandidates (jet daughter) or lostTracks (merged) | deltaR(p_trk, jetDir); TrackInfoBuilder.cc:63 (details) / :30 (no details) | identical |
| 5 | `Cpfcan_BtagPf_trackPParRatio` | ntuple_pfCands.cc:483 | `catchInfsAndBound(trackinfo.getTrackPParRatio(),0,-10,100)` | no details: candidate momentum | inf/NaN->0; clamp [-10, 100] | packedPFCandidates (jet daughter) or lostTracks (merged) | jetDir.Dot(p_trk)/\|p_trk\|; TrackInfoBuilder.cc:65 (details) / :32 (no details) | identical |
| 6 | `Cpfcan_BtagPf_trackSip2dVal` | ntuple_pfCands.cc:486 | `catchInfsAndBound(trackinfo.getTrackSip2dVal(), 0, -1,70 )` | no details -> 0 | inf/NaN->0; clamp [-1, 70] | packedPFCandidates (jet daughter) or lostTracks (merged) | IPTools::signedTransverseImpactParameter(tt, GlobalVector(jet.px,py,pz), PV); TrackInfoBuilder.cc:50,67 (details) / :33 (no details) | identical (flip=false) |
| 7 | `Cpfcan_BtagPf_trackSip2dSig` | ntuple_pfCands.cc:487 | `catchInfsAndBound(trackinfo.getTrackSip2dSig(), 0, -1,4e4 )` | no details -> 0 | inf/NaN->0; clamp [-1, 4e4] | packedPFCandidates (jet daughter) or lostTracks (merged) | same, .significance(); TrackInfoBuilder.cc:50,68 (details) / :34 (no details) | identical |
| 8 | `Cpfcan_BtagPf_trackSip3dVal` | ntuple_pfCands.cc:484 | `catchInfsAndBound(trackinfo.getTrackSip3dVal(), 0, -1,1e5 )` | no details -> 0 | inf/NaN->0; clamp [-1, 1e5] | packedPFCandidates (jet daughter) or lostTracks (merged) | IPTools::signedImpactParameter3D; TrackInfoBuilder.cc:51,69 (details) / :35 (no details) | identical |
| 9 | `Cpfcan_BtagPf_trackSip3dSig` | ntuple_pfCands.cc:485 | `catchInfsAndBound(trackinfo.getTrackSip3dSig(), 0, -1,4e4 )` | no details -> 0 | inf/NaN->0; clamp [-1, 4e4] | packedPFCandidates (jet daughter) or lostTracks (merged) | same, .significance(); TrackInfoBuilder.cc:51,70 (details) / :36 (no details) | identical |
| 10 | `Cpfcan_BtagPf_trackJetDistVal` | ntuple_pfCands.cc:489 | `catchInfsAndBound(trackinfo.getTrackJetDistVal(),0,-20,1 )` | no details -> 0 | inf/NaN->0; clamp [-20, 1] | packedPFCandidates (jet daughter) or lostTracks (merged) | IPTools::jetTrackDistance(...).value(); TrackInfoBuilder.cc:52,73 (details) / :38 (no details) | identical |
| 11 | `Cpfcan_ptrel` | ntuple_pfCands.cc:410 | `catchInfsAndBound(PackedCandidate_->pt()/jet_uncorr_pt,0,-1,0,-1)` | - | inf/NaN->0; x-1, clamp [-1, 0] | packedPFCandidates (jet daughter) or lostTracks (merged) | pt() / jet.correctedJet("Uncorrected").pt() | **differs**: v2 = clamp(pt*w_PUPPI / jet.pt() - 1, -1, 0) with w from a PUPPI ValueMap; jet.pt() is the raw pt when v2 runs through updateJetCollection (JEC undone) |
| 12 | `Cpfcan_qdotp` | ntuple_pfCands.cc:442 | `PackedCandidate_->charge()*PackedCandidate_->pt()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | charge()*pt() | absent |
| 13 | `Cpfcan_qoverp` | ntuple_pfCands.cc:443 | `PackedCandidate_->charge()/PackedCandidate_->pt()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | charge()/pt() | absent |
| 14 | `Cpfcan_drminsv` | ntuple_pfCands.cc:527 | `catchInfsAndBound(drminpfcandsv_,0,-0.4,0,-0.4)` | no SV within 0.4 -> 0.4 (stored 0) | inf/NaN->0; x-0.4, clamp [-0.4, 0] | all slimmedSecondaryVertices of the event | mindrsvpfcand(): min dR(SV, cand), start 0.4 (pfCands.cc:681-692) | identical for R=0.4 |
| 15 | `Cpfcan_distminsv2` | ntuple_pfCands.cc:473 | `eng_mindistsv` | - | raw | all slimmedSecondaryVertices | log(\|Cpfcan_distminsv\|+1) (pfCands.cc:469-473) | absent |
| 16 | `Cpfcan_VTX_ass` | ntuple_pfCands.cc:438 | `PackedCandidate_->pvAssociationQuality()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | pvAssociationQuality() | identical (vtx_ass) |
| 17 | `Cpfcan_chi2` | ntuple_pfCands.cc:522 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(PackedCandidate_->pseudoTrack().normalizedChi2(),300,-1,300) : -1` | no details -> -1 | inf/NaN->300; clamp [-1, 300] | packedPFCandidates (jet daughter) or lostTracks (merged) | pseudoTrack().normalizedChi2() | identical |
| 18 | `Cpfcan_quality` | ntuple_pfCands.cc:525 | `PackedCandidate_->hasTrackDetails() ? PackedCandidate_->pseudoTrack().qualityMask() : (1 << reco::TrackBase::loose)` | no details -> 1<<loose (=1) | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | pseudoTrack().qualityMask() | identical |
| 19 | `Cpfcan_charge` | ntuple_pfCands.cc:510 | `cand_charge_` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | charge() | identical |
| 20 | `Cpfcan_dz` | ntuple_pfCands.cc:434 | `PackedCandidate_->dz()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | dz() | identical up to non-finite (v2 catch_infs) |
| 21 | `Cpfcan_BtagPf_trackDecayLen` | ntuple_pfCands.cc:488 | `trackinfo.getTrackJetDecayLen()` | no details -> 0 | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | IPTools::signedDecayLength3D(...).value(); TrackInfoBuilder.cc:53,72 (details) / :37 (no details) | identical |
| 22 | `Cpfcan_HadFrac` | ntuple_pfCands.cc:452 | `PackedCandidate_->hcalFraction()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | hcalFraction() | identical; 0 on lost tracks |
| 23 | `Cpfcan_CaloFrac` | ntuple_pfCands.cc:451 | `PackedCandidate_->caloFraction()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | caloFraction() | identical; 0 on lost tracks |
| 24 | `Cpfcan_pdgID` | ntuple_pfCands.cc:402 | `pdgid_` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | pdgIDCategory(): e=0, mu=1, gamma=2, neutral had=3, charged had=4, HF had=5, HF em=6, else 7 (pfCands.cc:278-303) | identical mapping |
| 25 | `Cpfcan_lostInnerHits` | ntuple_pfCands.cc:511 | `catchInfs(PackedCandidate_->lostInnerHits(),2)` | non-finite -> 2 | inf/NaN->2; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | lostInnerHits() | identical |
| 26 | `Cpfcan_numberOfPixelHits` | ntuple_pfCands.cc:512 | `catchInfs(PackedCandidate_->numberOfPixelHits(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | numberOfPixelHits() | identical |
| 27 | `Cpfcan_numberOfStripHits` | ntuple_pfCands.cc:513 | `catchInfs(PackedCandidate_->numberOfHits()-PackedCandidate_->numberOfPixelHits(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | numberOfHits()-numberOfPixelHits() | **differs**: v2 numberOfStripHits = stripLayersWithMeasurement() |
| 28 | `Cpfcan_tau_signal` | ntuple_pfCands.cc:505,507 | `1.0 / else: 0.0` | - | raw | slimmedTaus with pt>=5, \|eta\|<=2.5 (pfCands.cc:319-335) | p4() == any tau signalCands() p4 (float equality) | absent |
| 29 | `Cpfcan_puppiw` | ntuple_pfCands.cc:463 | `PackedCandidate_->puppiWeight()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | puppiWeight() as stored in MiniAOD | **differs**: v2 takes the weight from a puppi ValueMap |
| 30 | `Cpfcan_dxy` | ntuple_pfCands.cc:416 | `catchInfsAndBound(PackedCandidate_->dxy(),0,-50,50)` | - | inf/NaN->0; clamp [-50, 50] | packedPFCandidates (jet daughter) or lostTracks (merged) | dxy() (signed) | differs only by the clamp (v2 catch_infs(dxy), unclamped); never active since \|dxy\|<30 is a selection cut |
| 31 | `Cpfcan_dzsig` | ntuple_pfCands.cc:436 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(PackedCandidate_->dz()/PackedCandidate_->dzError(),0.,-2000,2000) : 0.` | no details -> 0 | inf/NaN->0.; clamp [-2000, 2000] | packedPFCandidates (jet daughter) or lostTracks (merged) | dz()/dzError() | **differs**: v2 unclamped, guard bestTrack() |
| 32 | `Cpfcan_dzerrinv` | ntuple_pfCands.cc:435 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(1/PackedCandidate_->dzError(),0,-1, 10000.) : -1` | no details -> -1 | inf/NaN->0; clamp [-1, 10000.] | packedPFCandidates (jet daughter) or lostTracks (merged) | 1/dzError() | absent |
| 33 | `Cpfcan_dzAssociatedPV` | ntuple_pfCands.cc:437 | `catchInfs(PackedCandidate_->dzAssociatedPV(),0)` | non-finite -> 0 | inf/NaN->0; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | dzAssociatedPV() | absent |
| 34 | `Cpfcan_trackHighPurity` | ntuple_pfCands.cc:518 | `PackedCandidate_->trackHighPurity()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | trackHighPurity() | absent |
| 35 | `Cpfcan_numberOfHits` | ntuple_pfCands.cc:515 | `catchInfs(PackedCandidate_->numberOfHits(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | numberOfHits() | absent |
| 36 | `Cpfcan_numberOfPixelLayers` | ntuple_pfCands.cc:516 | `catchInfs(PackedCandidate_->pixelLayersWithMeasurement(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | pixelLayersWithMeasurement() | absent |
| 37 | `Cpfcan_numberOfTrackerLayers` | ntuple_pfCands.cc:517 | `catchInfs(PackedCandidate_->trackerLayersWithMeasurement(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | trackerLayersWithMeasurement() | absent |
| 38 | `Cpfcan_numberOfStripLayers` | ntuple_pfCands.cc:514 | `catchInfs(PackedCandidate_->stripLayersWithMeasurement(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | packedPFCandidates (jet daughter) or lostTracks (merged) | stripLayersWithMeasurement() | absent as such (= v2's `numberOfStripHits`) |
| 39 | `Cpfcan_ptErr` | ntuple_pfCands.cc:519 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(PackedCandidate_->pseudoTrack().ptError(),-1,-1,1e5) : -1` | no details -> -1; non-finite -> -1 | inf/NaN->-1; clamp [-1, 1e5] | packedPFCandidates (jet daughter) or lostTracks (merged) | pseudoTrack().ptError() | absent |
| 40 | `Cpfcan_trkAlgo` | ntuple_pfCands.cc:520 | `PackedCandidate_->trkOriginalAlgo()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | trkOriginalAlgo() (0 = undef) | absent |
| 41 | `Cpfcan_puppiwNoLep` | ntuple_pfCands.cc:464 | `PackedCandidate_->puppiWeightNoLep()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | puppiWeightNoLep() as stored | absent |
| 42 | `Cpfcan_firsthit_subdet` | ntuple_pfCands.cc:421,426 | `reco::HitPattern::getSubStructure(firsthit) / else: -1` | firstHit()==0 -> -1 | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | reco::HitPattern::getSubStructure(firstHit()) | absent |
| 43 | `Cpfcan_firsthit_layer` | ntuple_pfCands.cc:422,427 | `reco::HitPattern::getLayer(firsthit) / else: -1` | firstHit()==0 -> -1 | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | reco::HitPattern::getLayer(firstHit()) | absent |
| 44 | `Cpfcan_firsthit_valid` | ntuple_pfCands.cc:423,428 | `reco::HitPattern::validHitFilter(firsthit) / else: 0` | firstHit()==0 -> 0 | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | reco::HitPattern::validHitFilter(firstHit()) | absent |
| 45 | `Cpfcan_matchedToSV` | ntuple_pfCands.cc:532,536 | `1 / else: 0` | - | raw | daughters of all slimmedSecondaryVertices (pfCands.cc:337-344) | (ProductID,key) of the candidate Ptr found among SV daughterPtrVector() | absent |
| 46 | `Cpfcan_erel` | ntuple_pfCands.cc:411 | `catchInfsAndBound(PackedCandidate_->energy()/jet_uncorr_e,0,-1,0,-1)` | - | inf/NaN->0; x-1, clamp [-1, 0] | packedPFCandidates (jet daughter) or lostTracks (merged) | energy() / jet.correctedJet("Uncorrected").energy() | **differs**: v2 = E*w_PUPPI / jet.energy() (raw energy through updateJetCollection), no clamp, no offset |
| 47 | `Cpfcan_etarel` | ntuple_pfCands.cc:414 | `catchInfsAndBound(fabs(PackedCandidate_->eta()-jet.eta()),0,-2,0,-0.5)` | - | inf/NaN->0; x-0.5, clamp [-2, 0] | packedPFCandidates (jet daughter) or lostTracks (merged) | \|eta - jet.eta()\| | **differs**: v2 = sign(jet eta)*(eta - jet eta), raw |
| 48 | `Cpfcan_phirel` | ntuple_pfCands.cc:413 | `catchInfsAndBound(fabs(reco::deltaPhi(PackedCandidate_->phi(),jet.phi())),0,-2,0,-0.5)` | - | inf/NaN->0; x-0.5, clamp [-2, 0] | packedPFCandidates (jet daughter) or lostTracks (merged) | \|deltaPhi(phi, jet.phi())\| | absent for charged (v2 neutral has this formula) |
| 49 | `Cpfcan_deltaR` | ntuple_pfCands.cc:415 | `catchInfsAndBound(reco::deltaR(*PackedCandidate_,jet),0,-0.6,0,-0.6)` | - | inf/NaN->0; x-0.6, clamp [-0.6, 0] | packedPFCandidates (jet daughter) or lostTracks (merged) | deltaR(cand, jet) | **differs**: v2 charged deltaR is raw (no clamp, no offset) |
| 50 | `Cpfcan_dxysig` | ntuple_pfCands.cc:432 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(fabs(PackedCandidate_->dxy()/PackedCandidate_->dxyError()),0.,-2000,2000) : 0.` | no details -> 0 | inf/NaN->0.; clamp [-2000, 2000] | packedPFCandidates (jet daughter) or lostTracks (merged) | \|dxy()/dxyError()\| (absolute value!) | **differs**: v2 signed, unclamped, guard bestTrack() |
| 51 | `Cpfcan_dxyerrinv` | ntuple_pfCands.cc:431 | `PackedCandidate_->hasTrackDetails() ? catchInfsAndBound(1/PackedCandidate_->dxyError(),0,-1, 10000.) : -1` | no details -> -1 | inf/NaN->0; clamp [-1, 10000.] | packedPFCandidates (jet daughter) or lostTracks (merged) | 1/dxyError() | absent |
| 52 | `Cpfcan_fromPV` | ntuple_pfCands.cc:440 | `PackedCandidate_->fromPV()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | fromPV() | absent |
| 53 | `Cpfcan_qp` | ntuple_pfCands.cc:441 | `(PackedCandidate_->charge()*PackedCandidate_->pt())/jet_uncorr_pt` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | charge()*pt()/jet_uncorr_pt | absent |
| 54 | `Cpfcan_distminsv` | ntuple_pfCands.cc:472 | `mindistsv` | invalid transient track (no details) or no SV -> 0 | raw | all slimmedSecondaryVertices | mindistsvpfcand(ttrack) (pfCands.cc:694-733): for the SV with the smallest 3D distance d between the track's impact point extrapolated to the SV and the SV, `1/(sign*d + 0.001)`, sign = sign((IP point - SV) . p_SV) | identical algorithm (deep_helpers mindistsvpfcand) |
| 55 | `Cpfcan_ECaloDiff` | ntuple_pfCands.cc:453 | `(PackedCandidate_->caloFraction()-2*PackedCandidate_->hcalFraction())*PackedCandidate_->energy()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | (caloFraction()-2*hcalFraction())*energy() | absent |
| 56 | `Cpfcan_BtagPf_trackMomentum` | ntuple_pfCands.cc:476 | `catchInfsAndBound(trackinfo.getTrackMomentum(),0,0 ,1000)` | no details: candidate p() | inf/NaN->0; clamp [0, 1000] | packedPFCandidates (jet daughter) or lostTracks (merged) | \|p_trk\|; TrackInfoBuilder.cc:58 (details) / :25 (no details) | absent (v2 builder has no getter) |
| 57 | `Cpfcan_BtagPf_trackEta` | ntuple_pfCands.cc:477 | `catchInfsAndBound(trackinfo.getTrackEta() , 0,-5,5)` | no details: candidate eta() | inf/NaN->0; clamp [-5, 5] | packedPFCandidates (jet daughter) or lostTracks (merged) | p_trk.Eta(); TrackInfoBuilder.cc:59 (details) / :26 (no details) | absent |
| 58 | `Cpfcan_BtagPf_trackPtRatio` | ntuple_pfCands.cc:482 | `catchInfsAndBound(trackinfo.getTrackPtRatio(), 0,-1,10 )` | no details: candidate momentum | inf/NaN->0; clamp [-1, 10] | packedPFCandidates (jet daughter) or lostTracks (merged) | p_trk.Perp(jetDir)/\|p_trk\|; TrackInfoBuilder.cc:64 (details) / :31 (no details) | identical |
| 59 | `Cpfcan_isLostTrack` | ntuple_pfCands.cc:540 | `chargedList.at(fillntupleentry).isLostTrack ? 1.0 : 0.0` | - | raw | unified charged list (ChargedCandidateCollector) | 1 for entries taken from lostTracks | absent (v2 has a separate 5-slot lost-track block) |
| 60 | `Cpfcan_px` | ntuple_pfCands.cc:405 | `PackedCandidate_->px()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | px() | identical |
| 61 | `Cpfcan_py` | ntuple_pfCands.cc:406 | `PackedCandidate_->py()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | py() | identical |
| 62 | `Cpfcan_pz` | ntuple_pfCands.cc:407 | `PackedCandidate_->pz()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | pz() | identical |
| 63 | `Cpfcan_e` | ntuple_pfCands.cc:412 | `PackedCandidate_->energy()` | - | raw | packedPFCandidates (jet daughter) or lostTracks (merged) | energy() | identical |

#### `npf` input: shape ['batch', 'n_npf', 18], 18 features, trained max rows 20

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `Npfcan_pt` | ntuple_pfCands.cc:588 | `PackedCandidate_->pt()` | - | raw | packedPFCandidates (jet daughter, charge==0) | pt() | identical |
| 1 | `Npfcan_ptrel` | ntuple_pfCands.cc:594 | `catchInfsAndBound(PackedCandidate_->pt()/jet_uncorr_pt,0,-1,0,-1)` | - | inf/NaN->0; x-1, clamp [-1, 0] | packedPFCandidates (jet daughter, charge==0) | pt()/jet_uncorr_pt | **differs**: v2 = clamp(pt*w_PUPPI / jet.pt() - 1, -1, 0), w from a PUPPI ValueMap, jet.pt() raw through updateJetCollection |
| 2 | `Npfcan_etarel` | ntuple_pfCands.cc:600 | `catchInfsAndBound(fabs(PackedCandidate_->eta()-jet.eta()),0,-2,0,-0.5)` | - | inf/NaN->0; x-0.5, clamp [-2, 0] | packedPFCandidates (jet daughter, charge==0) | \|eta - jet.eta()\| | identical |
| 3 | `Npfcan_phirel` | ntuple_pfCands.cc:599 | `catchInfsAndBound(fabs(reco::deltaPhi(PackedCandidate_->phi(),jet.phi())),0,-2,0,-0.5)` | - | inf/NaN->0; x-0.5, clamp [-2, 0] | packedPFCandidates (jet daughter, charge==0) | \|deltaPhi(phi, jet.phi())\| | identical |
| 4 | `Npfcan_deltaR` | ntuple_pfCands.cc:601 | `catchInfsAndBound(reco::deltaR(*PackedCandidate_,jet),0,-0.6,0,-0.6)` | - | inf/NaN->0; x-0.6, clamp [-0.6, 0] | packedPFCandidates (jet daughter, charge==0) | deltaR(cand, jet) | identical |
| 5 | `Npfcan_isGamma` | ntuple_pfCands.cc:602,603 | `0 ; then if(fabs(PackedCandidate_->pdgId())==22) 1` | - | raw | packedPFCandidates (jet daughter, charge==0) | \|pdgId()\|==22 | identical |
| 6 | `Npfcan_HadFrac` | ntuple_pfCands.cc:605 | `PackedCandidate_->hcalFraction()` | - | raw | packedPFCandidates (jet daughter, charge==0) | hcalFraction() | identical (hadFrac) |
| 7 | `Npfcan_drminsv` | ntuple_pfCands.cc:610 | `catchInfsAndBound(drminpfcandsv_,0,-0.4,0,-0.4)` | no SV within 0.4 -> 0.4 (stored 0) | inf/NaN->0; x-0.4, clamp [-0.4, 0] | all slimmedSecondaryVertices | mindrsvpfcand() (pfCands.cc:681-692) | identical for R=0.4 |
| 8 | `Npfcan_tau_signal` | ntuple_pfCands.cc:613,615 | `1.0 / else: 0.0` | - | raw | slimmedTaus with pt>=5, \|eta\|<=2.5 | p4() == any tau signalCands() p4 | absent |
| 9 | `Npfcan_puppiw` | ntuple_pfCands.cc:597 | `PackedCandidate_->puppiWeight()` | - | raw | packedPFCandidates (jet daughter, charge==0) | puppiWeight() as stored | **differs**: v2 from a puppi ValueMap |
| 10 | `Npfcan_puppiwNoLep` | ntuple_pfCands.cc:598 | `PackedCandidate_->puppiWeightNoLep()` | - | raw | packedPFCandidates (jet daughter, charge==0) | puppiWeightNoLep() as stored | absent |
| 11 | `Npfcan_erel` | ntuple_pfCands.cc:595 | `catchInfsAndBound(PackedCandidate_->energy()/jet_uncorr_e,0,-1,0,-1)` | - | inf/NaN->0; x-1, clamp [-1, 0] | packedPFCandidates (jet daughter, charge==0) | energy()/jet_uncorr_e | **differs**: v2 = E*w_PUPPI / jet.energy() (raw energy through updateJetCollection), no clamp, no offset |
| 12 | `Npfcan_CaloFrac` | ntuple_pfCands.cc:604 | `PackedCandidate_->caloFraction()` | - | raw | packedPFCandidates (jet daughter, charge==0) | caloFraction() | absent |
| 13 | `Npfcan_ECaloDiff` | ntuple_pfCands.cc:606 | `(PackedCandidate_->caloFraction()-2*PackedCandidate_->hcalFraction())*PackedCandidate_->energy()` | - | raw | packedPFCandidates (jet daughter, charge==0) | (caloFraction()-2*hcalFraction())*energy() | absent |
| 14 | `Npfcan_px` | ntuple_pfCands.cc:589 | `PackedCandidate_->px()` | - | raw | packedPFCandidates (jet daughter, charge==0) | px() | identical |
| 15 | `Npfcan_py` | ntuple_pfCands.cc:590 | `PackedCandidate_->py()` | - | raw | packedPFCandidates (jet daughter, charge==0) | py() | identical |
| 16 | `Npfcan_pz` | ntuple_pfCands.cc:591 | `PackedCandidate_->pz()` | - | raw | packedPFCandidates (jet daughter, charge==0) | pz() | identical |
| 17 | `Npfcan_e` | ntuple_pfCands.cc:596 | `PackedCandidate_->energy()` | - | raw | packedPFCandidates (jet daughter, charge==0) | energy() | identical |

#### `vtx` input: shape ['batch', 'n_vtx', 21], 21 features, trained max rows 6

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `sv_pt` | ntuple_SV.cc:168 | `sv.pt()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | pt() | identical |
| 1 | `sv_deltaR` | ntuple_SV.cc:176 | `catchInfsAndBound(fabs(reco::deltaR(sv,jet))-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | \|deltaR(sv, jet)\| | ~identical: v2 uses deltaR(sv, jet.momentum().Unit()); same value up to float rounding |
| 2 | `sv_mass` | ntuple_SV.cc:177 | `sv.mass()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | mass() | identical |
| 3 | `sv_ntracks` | ntuple_SV.cc:178 | `sv.numberOfDaughters()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | numberOfDaughters() | identical |
| 4 | `sv_etarel` | ntuple_SV.cc:174 | `catchInfsAndBound(fabs(sv.eta()-jet.eta())-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | \|eta - jet.eta()\| | identical |
| 5 | `sv_phirel` | ntuple_SV.cc:175 | `catchInfsAndBound(fabs(reco::deltaPhi(sv.phi(),jet.phi()))-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | \|deltaPhi(phi, jet.phi())\| | identical |
| 6 | `sv_chi2` | ntuple_SV.cc:179 | `sv.vertexChi2()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | vertexChi2() | identical |
| 7 | `sv_normchi2` | ntuple_SV.cc:181 | `catchInfsAndBound(sv_chi2_[sv_num_]/sv_ndf_[sv_num_],1000,-1000,1000)` | non-finite -> 1000 | inf/NaN->1000; clamp [-1000, 1000] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | (float)sv_chi2_/(float)sv_ndf_ | ~identical: v2 divides float chi2 by double vertexNdof() |
| 8 | `sv_dxy` | ntuple_SV.cc:182 | `deep_ntuples::vertexDxy(sv,pv).value()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | deep_ntuples::vertexDxy(sv,pv).value() (VertexDistanceXY) | identical |
| 9 | `sv_dxysig` | ntuple_SV.cc:185 | `catchInfsAndBound(sv_dxy_[sv_num_]/deep_ntuples::vertexDxy(sv,pv).error() ,0,-1,800)` | non-finite -> 0 | inf/NaN->0; clamp [-1, 800] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | (float)sv_dxy_ / vertexDxy(sv,pv).error() | ~identical: v2 divides double value by double error (DN rounds the value to float first) |
| 10 | `sv_d3d` | ntuple_SV.cc:186 | `deep_ntuples::vertexD3d(sv,pv).value()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | vertexD3d(sv,pv).value() (VertexDistance3D) | identical |
| 11 | `sv_d3dsig` | ntuple_SV.cc:189 | `catchInfsAndBound(deep_ntuples::vertexD3d(sv,pv).value()/deep_ntuples::vertexD3d(sv,pv).error(),0,-1,800)` | non-finite -> 0 | inf/NaN->0; clamp [-1, 800] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | vertexD3d.value()/vertexD3d.error() | identical |
| 12 | `sv_costhetasvpv` | ntuple_SV.cc:190 | `deep_ntuples::vertexDdotP(sv,pv)` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | vertexDdotP(sv,pv) = p.Unit().Dot((sv-pv).Unit()) | identical (flip=false) |
| 13 | `sv_enratio` | ntuple_SV.cc:193 | `sv.energy()/jet_uncorr_e` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | energy()/jet_uncorr_e (no catchInfs) | ~identical: v2 = E / jet.energy(), the raw energy when v2 runs through updateJetCollection (double vs float denominator) |
| 14 | `sv_ptrel` | ntuple_SV.cc:262 | `catchInfs(sv.pt()/jet_uncorr_pt, 0)` | non-finite -> 0 | inf/NaN->0; no clamp | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | pt()/jet_uncorr_pt | ~identical: v2 = pt / jet.pt(), the raw pt through updateJetCollection; no catch_infs, double vs float denominator |
| 15 | `sv_masscor` | ntuple_SV.cc:267 | `catchInfsAndBound(std::sqrt(sv.mass()*sv.mass() + svp*svp*sintheta*sintheta) + svp*sintheta, 0, 0, 1000)` | - | inf/NaN->0; clamp [0, 1000] | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | sqrt(m^2+p^2 sin^2)+p sin, float math, sin = sqrt(max(0,1-cos^2)) from sv_costhetasvpv, p = sv.p() (SV.cc:264-267) | absent |
| 16 | `sv_dzToPV` | ntuple_SV.cc:263 | `sv.vz() - pv.z()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | vz() - pv.z() | absent |
| 17 | `sv_px` | ntuple_SV.cc:169 | `sv.px()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | px() | identical |
| 18 | `sv_py` | ntuple_SV.cc:170 | `sv.py()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | py() | identical |
| 19 | `sv_pz` | ntuple_SV.cc:171 | `sv.pz()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | pz() | identical |
| 20 | `sv_e` | ntuple_SV.cc:194 | `sv.energy()` | - | raw | slimmedSecondaryVertices, dR(sv,jet)<=0.4 | energy() | identical |

#### `lt` input: shape ['batch', 'n_lt', 27], 27 features, trained max rows 6

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `v0_pt` | ntuple_V0.cc:177 | `sv.pt()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | pt() | absent (no V0 block in v2) |
| 1 | `v0_ptrel` | ntuple_V0.cc:205 | `catchInfs(sv.pt()/jet_uncorr_pt, 0)` | non-finite -> 0 | inf/NaN->0; no clamp | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | pt()/jet_uncorr_pt | absent |
| 2 | `v0_deltaR` | ntuple_V0.cc:185 | `catchInfsAndBound(fabs(reco::deltaR(sv,jet))-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | \|deltaR(v0, jet)\| | absent |
| 3 | `v0_etarel` | ntuple_V0.cc:183 | `catchInfsAndBound(fabs(sv.eta()-jet.eta())-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | \|eta - jet.eta()\| | absent |
| 4 | `v0_phirel` | ntuple_V0.cc:184 | `catchInfsAndBound(fabs(reco::deltaPhi(sv.phi(),jet.phi()))-0.5,0,-2,0)` | - | inf/NaN->0; clamp [-2, 0] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | \|deltaPhi(phi, jet.phi())\| | absent |
| 5 | `v0_mass` | ntuple_V0.cc:186 | `sv.mass()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | mass() (producer's fit hypothesis) | absent |
| 6 | `v0_ntracks` | ntuple_V0.cc:187 | `sv.numberOfDaughters()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | numberOfDaughters() | absent |
| 7 | `v0_chi2` | ntuple_V0.cc:188 | `sv.vertexChi2()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexChi2() | absent |
| 8 | `v0_normchi2` | ntuple_V0.cc:190 | `catchInfsAndBound(v0_chi2_[v0_num_]/v0_ndf_[v0_num_],1000,-1000,1000)` | non-finite -> 1000 | inf/NaN->1000; clamp [-1000, 1000] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | (float)chi2/(float)ndf | absent |
| 9 | `v0_dxy` | ntuple_V0.cc:191 | `deep_ntuples::vertexDxy(sv,pv).value()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexDxy(v0,pv).value() | absent |
| 10 | `v0_dxysig` | ntuple_V0.cc:194 | `catchInfsAndBound(v0_dxy_[v0_num_]/deep_ntuples::vertexDxy(sv,pv).error() ,0,-1,800)` | non-finite -> 0 | inf/NaN->0; clamp [-1, 800] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | (float)v0_dxy_ / vertexDxy.error() | absent |
| 11 | `v0_d3d` | ntuple_V0.cc:195 | `deep_ntuples::vertexD3d(sv,pv).value()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexD3d(v0,pv).value() | absent |
| 12 | `v0_d3dsig` | ntuple_V0.cc:198 | `catchInfsAndBound(deep_ntuples::vertexD3d(sv,pv).value()/deep_ntuples::vertexD3d(sv,pv).error(),0,-1,800)` | non-finite -> 0 | inf/NaN->0; clamp [-1, 800] | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexD3d.value()/vertexD3d.error() | absent |
| 13 | `v0_dxyerr_raw` | ntuple_V0.cc:193 | `catchInfs(deep_ntuples::vertexDxy(sv,pv).error(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexDxy.error() | absent |
| 14 | `v0_d3derr_raw` | ntuple_V0.cc:197 | `catchInfs(deep_ntuples::vertexD3d(sv,pv).error(),-1)` | non-finite -> -1 | inf/NaN->-1; no clamp | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexD3d.error() | absent |
| 15 | `v0_costhetasvpv` | ntuple_V0.cc:199 | `deep_ntuples::vertexDdotP(sv,pv)` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vertexDdotP(v0,pv) | absent |
| 16 | `v0_enratio` | ntuple_V0.cc:202 | `sv.energy()/jet_uncorr_e` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | energy()/jet_uncorr_e (no catchInfs) | absent |
| 17 | `v0_dzToPV` | ntuple_V0.cc:206 | `sv.vz() - pv.z()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | vz() - pv.z() | absent |
| 18 | `v0_pdgId` | ntuple_V0.cc:225 | `hypId == 310 ? 310 : (leadDauCharge < 0 ? -3122 : 3122)` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | mass()<0.8 ? 310 : (leadDauCharge<0 ? -3122 : 3122) (V0.cc:48-50) | absent |
| 19 | `v0_dauPtAsym` | ntuple_V0.cc:219 | `catchInfs(dauPtAsym, 0)` | <2 daughters -> 0; non-finite -> 0 | inf/NaN->0; no clamp | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | (p_lead-p_sub)/(p_lead+p_sub), lead = higher \|p\| (ties: daughter 0) | absent |
| 20 | `v0_leadDauCharge` | ntuple_V0.cc:220 | `leadDauCharge` | <2 daughters -> 0 | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | lead daughter charge() | absent |
| 21 | `v0_matchedToSV` | ntuple_V0.cc:231 | `matchedToSV` | - | raw | daughters of slimmedSecondaryVertices with dR(sv,jet)<=0.4 (V0.cc:164-170) | any daughter (ProductID,key) shared | absent |
| 22 | `v0_ksLambdaOverlap` | ntuple_V0.cc:232 | `pairHypotheses[makeDauPairKey(sv)].size() >= 2 ? 1 : 0` | - | raw | full merged V0 list of the event (V0.cc:144-148) | same unordered daughter pair under >=2 hypotheses | absent |
| 23 | `v0_px` | ntuple_V0.cc:178 | `sv.px()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | px() | absent |
| 24 | `v0_py` | ntuple_V0.cc:179 | `sv.py()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | py() | absent |
| 25 | `v0_pz` | ntuple_V0.cc:180 | `sv.pz()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | pz() | absent |
| 26 | `v0_e` | ntuple_V0.cc:203 | `sv.energy()` | - | raw | slimmedKshortVertices + slimmedLambdaVertices (merged), dR<=0.4 | energy() | absent |

#### `pair` input: shape ['batch', 'n_pair', 17], 17 features, trained max rows 300

| # | feature | source @12636f3 | stored expression (verbatim RHS) | guard -> default | encoding | collection | definition / accessor | CMSSW UParT v2 |
|---|---|---|---|---|---|---|---|---|
| 0 | `pair_pca_distpv` | ntuple_pairwise.cc:180 | `trkpairinfo.pca_distpv()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | \|crossingPoint - PV\| (TrackPairInfoBuilder.cc:103,108,130) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 1 | `pair_pca_distance` | ntuple_pairwise.cc:181 | `trkpairinfo.pca_distance()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | TwoTrackMinimumDistance::distance() (TrackPairInfoBuilder.cc:111,131) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 2 | `pair_dotprod1` | ntuple_pairwise.cc:203 | `trkpairinfo.dotprodTrack()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(PCA_j - PV) . unit(dir_j at impact point) (TrackPairInfoBuilder.cc:118,150) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 3 | `pair_dotprod2` | ntuple_pairwise.cc:204 | `trkpairinfo.dotprodSeed()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(PCA_i - PV) . unit(dir_i at impact point) (TrackPairInfoBuilder.cc:119,151) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 4 | `pair_pca_dist1` | ntuple_pairwise.cc:206 | `trkpairinfo.pcaSeed_dist()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | \|PCA_i - PV\| (TrackPairInfoBuilder.cc:109,152) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 5 | `pair_pca_dist2` | ntuple_pairwise.cc:207 | `trkpairinfo.pcaTrack_dist()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | \|PCA_j - PV\| (TrackPairInfoBuilder.cc:110,153) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 6 | `pair_pca_jetAxis_dist` | ntuple_pairwise.cc:214 | `trkpairinfo.pca_jetAxis_dist()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | distance of the crossing point to Line(PV, jet direction) (TrackPairInfoBuilder.cc:121-124,165) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 7 | `pair_pca_jetAxis_dotprod` | ntuple_pairwise.cc:215 | `trkpairinfo.pca_jetAxis_dotprod()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(p_i+p_j) . unit(jet p) (TrackPairInfoBuilder.cc:105,166) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 8 | `pair_pca_jetAxis_dEta` | ntuple_pairwise.cc:216 | `trkpairinfo.pca_jetAxis_dEta()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | \|eta(PCA-PV) - eta(jet p)\| (TrackPairInfoBuilder.cc:167) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 9 | `pair_pca_jetAxis_dPhi` | ntuple_pairwise.cc:217 | `trkpairinfo.pca_jetAxis_dPhi()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | \|deltaPhi(phi(PCA-PV), phi(jet p))\|, in [0,pi] (TrackPairInfoBuilder.cc:168) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 10 | `pair_valid` | ntuple_pairwise.cc:219 | `trkpairinfo.valid()` | - | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | both legs have track details AND calculate() succeeded (TrackPairInfoBuilder.cc:83,179; pairwise.cc:175-178) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 11 | `pair_chargeProd` | ntuple_pairwise.cc:234 | `trkpairinfo.pair_chargeProd()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | q_i * q_j of the pseudo-tracks (TrackPairInfoBuilder.cc:175) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 12 | `pair_pca_significance` | ntuple_pairwise.cc:182 | `trkpairinfo.pca_significance()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0; NaN -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | VertexDistance3D(seed PCA, track PCA).significance() (TrackPairInfoBuilder.cc:100-101,133) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 13 | `pair_dotprod12_2D` | ntuple_pairwise.cc:209 | `trkpairinfo.dotprodTrackSeed2D()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(dir_j xy) . unit(dir_i xy) (TrackPairInfoBuilder.cc:113-114,160) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 14 | `pair_dotprod12_2DV` | ntuple_pairwise.cc:210 | `trkpairinfo.dotprodTrackSeed2DV()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit((PCA_j-PV) xy) . unit((PCA_i-PV) xy) (TrackPairInfoBuilder.cc:115-116,162) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 15 | `pair_dotprod12_3D` | ntuple_pairwise.cc:211 | `trkpairinfo.dotprodTrackSeed3D()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(dir_i) . unit(dir_j) (TrackPairInfoBuilder.cc:161) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |
| 16 | `pair_dotprod12_3DV` | ntuple_pairwise.cc:212 | `trkpairinfo.dotprodTrackSeed3DV()` | invalid pair (a leg without track details, or TwoTrackMinimumDistance fails) -> 0 | raw | seeds i>j among the first min(n,25) of the unified charged list; leg i = 'Seed' (it), leg j = 'Track' (tt) | unit(PCA_i-PV) . unit(PCA_j-PV) (TrackPairInfoBuilder.cc:163) | absent (no pair block in UParT v2; `FeatureTools/src/TrackPairInfoBuilder.cc` is an ancestor with unwrapped dPhi and no NaN guard) |

---

## 6. Traps and porting rules

### 6.1 Jet direction vs magnitude
- **The direction carries the corrected momentum.** `TrackInfoBuilder` (`TrackInfoBuilder.cc:17-78`), `ChargedCandidateCollector` (`:38-39`) and `TrackPairInfoBuilder` (`:85`) take `GlobalVector(jet.px(), jet.py(), jet.pz())`: the **corrected** momentum, converted to `float`.
- **The magnitude cancels in principle.** `IPTools` only uses the sign of a dot product or `direction.unit()` (release `TrackingTools/IPTools/src/IPTools.cc:74, 98, 113, 151, 187, 226`). `TrackPairInfoBuilder` uses `Line` (unit) and `.unit()/.eta()/.barePhi()`.
- **But rounding does not.** The float components depend on the JEC, so a different JEC can change IP and pair features in the **last bits**, and through `Sip2dSig` near-ties it can swap cpf slots.
- **Confirmed by V2:** with jets carrying the training JEC (`AK4PFPuppi` L1FastJet+L2Relative+L3Absolute from the event GT, as in the driver) the inputs are bit-identical. With raw jets (the v2-like default), 24 of 151 features differ in the last bits, and `trackDecayLen` beyond (A5).
- **Features that do not depend on the corrected vector:** the jet-relative kinematics (`*_ptrel`, `*_erel`, `*_etarel`, `*_phirel`, `*_deltaR`, `sv/v0_ptrel`, `sv/v0_enratio`) and the `BtagPf` track kinematics (EtaRel, PtRel, PPar, DeltaR, ratios). They use `jet.eta()/phi()`, the double unit vector `jetDir`, and the **uncorrected** pt and energy. Only the IP, decay-length and jet-distance features, and the pair features, take the float corrected-momentum vector.

### 6.2 Stale transient track
- `TrackInfoBuilder` resets `ttrack_` for candidates without track details (`TrackInfoBuilder.cc:40-43`, fix `1af1c7e`, an ancestor of `12636f3`). The training saw the fixed behaviour.
- So for no-details candidates `Cpfcan_distminsv = 0`, and pair legs without details give `pair_valid = 0` placeholder rows.
- Port the fixed version.

### 6.3 Sign conventions and folded values
- `Cpfcan_dxy` is **signed**.
- `Cpfcan_dxysig` is the **absolute value** `|dxy/dxyError|`. "Signed dxy" applies to `Cpfcan_dxy` only.
- `Cpfcan_dzsig` is signed.
- `pair_pca_jetAxis_dPhi` is wrapped to [0, π]; `pair_pca_jetAxis_dEta` is a plain absolute difference.

### 6.4 Decoded hit word
- `Cpfcan_firsthit_*` is decoded only when `firstHit() != 0`; the defaults are −1 / −1 / 0.
- `validHitFilter(0)` would wrongly return true, which is why the gate exists.

### 6.5 Matching keys
- `Cpfcan_matchedToSV` matches the candidate's Ptr on (ProductID, key) against the daughters of **all** `slimmedSecondaryVertices`. For daughters the Ptr is `jet.daughterPtr(i)`; for lost tracks it is `lostTracks.ptrAt(i)`. SV daughters are 100% packed PF candidates (integration-plan measurement), so the flag is 0 on merged lost tracks.
- `v0_matchedToSV` and `v0_ksLambdaOverlap` match on (ProductID, key).
- `*_tau_signal` uses **float `p4()` equality** with tau signal candidates. Keep it as is.

### 6.6 Placeholder and constant values on merged lost tracks
Lost tracks are not PF candidates. The integration plan measured (Summer24, not re-measured here) these values:
- `puppiWeight()` = `puppiWeightNoLep()` = 0, so `Cpfcan_puppiw` = `Cpfcan_puppiwNoLep` = 0;
- `caloFraction()` = `hcalFraction()` = 0, so `Cpfcan_CaloFrac` = `Cpfcan_HadFrac` = `Cpfcan_ECaloDiff` = 0;
- `Cpfcan_tau_signal` = 0, structurally;
- `pdgId` = ±211 for most lost tracks, so `Cpfcan_pdgID` = 4. Lost tracks associated with a muon carry ±13 (`Cpfcan_pdgID` = 1), seen in the ttdilep dump;
- `Cpfcan_matchedToSV` = 0.

Confirmed on the 9 lost-track rows in `test_vectors.npz` and the 24 lost-track rows of the 10-event ttdilep dump (phase 3), apart from the muon-associated `pdgID` = 1 rows noted above.

`firstHit()` is stored for about 21% of lost tracks below 0.95 GeV and for 100% above. CMSSW gets the same constants by reading the same accessors. **Never substitute a PUPPI ValueMap** (the v2 pattern); it would change these values.

### 6.7 Values that depend on the input collections
- `sv_*`, `*_drminsv`, `Cpfcan_distminsv(2)` and `Cpfcan_matchedToSV`: `slimmedSecondaryVertices`.
- `v0_*`: the K0s+Λ collections in this order. `v0_matchedToSV` uses `slimmedSecondaryVertices`.
- `*_tau_signal`: `slimmedTaus`.
- `*_puppiw*`: the weights stored in MiniAOD.
- `cpf`/`pair` content and order: `lostTracks`.
- Everything uses PV = `offlineSlimmedPrimaryVertices[0]`.
- The SV block's daughter averages (`sv_puppiw` etc.) are **not** model inputs.

### 6.8 Sort ties
- Every sort is `std::sort`, which is unstable, on `float` keys.
- **cpf:** full ties do occur. Candidates without track details have `Sip2dSig = 0`; `mindrsv = 0.4` whenever no SV is within 0.4; and packed pt values are quantised.
  - With ties, the slot order depends on the libstdc++ algorithm and on the input sequence: daughters first in daughter order, then lost tracks in collection order.
  - Port the input sequence and the comparator verbatim. V2 reports the slot agreement separately.
- **vtx/V0:** the full-event sort makes the order identical for every jet of the event, given the same input collection.

### 6.9 Arithmetic types
Reproduce the exact float/double mix, which matters at the last bit:
- `sv_normchi2` and `v0_normchi2` divide the **stored float** χ² by the stored float ndf.
- `sv_dxysig` and `v0_dxysig` divide the **stored float** dxy by the double error.
- `sv_masscor` is float math on the stored float cos θ.
- The charged-list cuts are `float` (§4).

### 6.10 Non-finite values
- b-hive **dropped** training jets with any non-finite particle feature.
- Raw features have no NaN guard: all pair features except `pair_pca_significance`, plus `Cpfcan_distminsv`, `sv_enratio`, `v0_enratio`. In practice they are finite.
- CMSSW must still sanitise them (open question Q1) and count the occurrences.

---

## 7. Release dependence (production 16_0_9/gcc13 vs integration 15_0_2/gcc12)

- **Helper sources.** These are identical between the two releases (diff of the release sources): `PackedCandidate`, `HitPattern.h`, `IPTools`, `TwoTrackMinimumDistance` (+ HelixHelix / LineLine / HelixLine), `TransientTrackBuilder`, `TrackTransientTrack`, `VertexDistance(XY)`, `AnalyticalImpactPointExtrapolator`, `AnalyticalTrajectoryExtrapolatorToLine`, `ClosestApproachInRPhi`, `FreeTrajectoryState`, `TrackBase`, `TaggingVariable` (`etaRel`), `deltaR`, `deltaPhi`, `Line`, `VertexCompositePtrCandidate`, `Vertex`.
- **Two differences, neither used:** `HitPattern.cc` (MTD/BTL only) and `VertexDistance3D::signedDistance` (a bug fix).
- **Compiler flags.** The release toolboxes set the same flags: `-O3`, `-march=x86-64-v3` with an x86-64-v2 fallback target, `-fno-math-errno`, no `-ffast-math`. The DeepNtuplizer `BuildFile.xml` files at `12636f3` add no compiler flags (only `EDM_PLUGIN`).
- **Measured by V2:** with the same jet input, the CMSSW_15_0_2/gcc12 port and the CMSSW_16_0_9/gcc13 production agree bit for bit on all 151 features and on every block's row order. No compiler, libstdc++ `std::sort` or ROOT GenVector effect is visible.
- **Python tooling.** uproot 5.3.3 in 15_0_2 cannot read the production RNTuples. The ntuple side of the closure runs under the 16_0_9 environment (uproot 5.6.6).

---

## 8. Questions settled in the producer phases

- **Q1, non-finite values.** Decided (as UParT v2): values that survive the DeepNtuplizer guards are set to 0 and counted (`n_nonfinite`). None were seen on 500 ttdilep events.
- **Q2, TagInfo jet collection.** Decided: by default as UParT v2 (jets with the JEC undone). The training-JEC alternative (`switchToTrainingJEC`) reproduces the training inputs bit for bit; the default does not for direction-sensitive track features (see A5).
- **Q3, `std::sort` across compilers.** Measured: with identical inputs (training-JEC jets) every cpf/npf/vtx/lt/pair block of 2,916 jets has the same row order in CMSSW_15_0_2/gcc12 as in the CMSSW_16_0_9/gcc13 production ntuple.
- **Q4, no-PV events.** Implemented as UParT v2: empty TagInfo collection.

## 9. How the tables were generated

- **Row order** comes from `io_spec.json`, never typed by hand.
- **Source line and expression** are located automatically, for every feature, by `make_feature_table.py` in the files `git show 12636f3:DeepNtuplizer/{src,interface}/…`. A copy of the script, the exported sources and the generated table is kept in `/eos/user/a/ademoor/UParT_v3_proto/validation/phase2_feature_table/`. The script fails if a feature is missing or matches no line (or more than two lines).
- **The other columns** (guard, collection, definition and v2 comparison) were written from reading the code at `12636f3` and the CMSSW_15_0_2 FeatureTools sources.
- **Cross-check against real training-format jets.** The 20 single jets and the batch case of `test_vectors.npz` satisfy:
  - every clamp range listed for `ptrel`, `erel`, `etarel`, `deltaR`, `drminsv`, `dxy`, `dxysig` ≥ 0 and `pair_pca_jetAxis_dPhi` in [0, π];
  - cpf rows non-increasing in `Sip2dSig`, vtx and lt rows non-increasing in `dxysig`;
  - pair counts ns(ns−1)/2, or 1 when ns ≤ 1, with `pair_valid=0` rows all zero;
  - the `v0_pdgId` rule, and the lost-track constants of §6.6.
