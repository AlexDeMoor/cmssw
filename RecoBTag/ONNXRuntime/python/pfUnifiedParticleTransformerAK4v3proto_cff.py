import FWCore.ParameterSet.Config as cms

# UParT v3 prototype (v3proto): TagInfos -> JetTags -> meta-discriminators, from MiniAOD.
# Pattern of pfUnifiedParticleTransformerAK4V1_cff.py; see RecoBTag/ONNXRuntime/README_UParTAK4v3proto.md.
#
# Jets: as UParT v2 inside updateJetCollection, the taggers run on the input jets with the JEC undone
# (PhysicsTools/PatAlgos/python/tools/jetTools.py: "b tagging needs to be run on uncorrected jets"), here
# slimmedJetsPuppi -> updatedPatJetsUParTAK4v3protoRaw. The JetTags are keyed to that raw collection; a jet
# updater that takes it as jetSource can attach them (see the nano customisation).
#
# Model file: FileInPath RecoBTag/Combined/data/UParTAK4/PUPPI/V02proto/UParTAK4_v3proto.onnx (not in cms-data;
# put it under $CMSSW_BASE/external/$SCRAM_ARCH/data/, see the README).

from PhysicsTools.PatAlgos.recoLayer0.jetCorrFactors_cfi import patJetCorrFactors
from PhysicsTools.PatAlgos.producersLayer1.jetUpdater_cfi import updatedPatJets
from RecoBTag.FeatureTools.pfUnifiedParticleTransformerAK4v3protoTagInfos_cfi import \
    pfUnifiedParticleTransformerAK4v3protoTagInfos as _tagInfos
from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3protoJetTags_cfi import \
    pfUnifiedParticleTransformerAK4v3protoJetTags as _jetTags
from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags_cfi import \
    pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags
from RecoBTag.ONNXRuntime.UParTAK4v3protoModelSpec import (CHARGE_CLASSES, FLAVOUR_CLASSES, chargeInstance,
                                                           flavourInstance, kcInstance)

# raw jets, exactly as updateJetCollection prepares them for b-tagging (JEC undone: no correction levels)
patJetCorrFactorsUParTAK4v3protoRaw = patJetCorrFactors.clone(
    src='slimmedJetsPuppi', primaryVertices='offlineSlimmedPrimaryVertices', payload='AK4PFchs', levels=[])
updatedPatJetsUParTAK4v3protoRaw = updatedPatJets.clone(
    jetSource='slimmedJetsPuppi', jetCorrFactorsSource=['patJetCorrFactorsUParTAK4v3protoRaw'], printWarning=False)

# Optional: the jets of the training ntuples (DeepNtuplizer driver: updateJetCollection with
# ('AK4PFPuppi', ['L1FastJet', 'L2Relative', 'L3Absolute'])). With these, the inputs reproduce the training ntuple
# bit for bit (input closure V2); with the v2-like raw jets, direction-sensitive track features differ in the last
# bits and trackDecayLen more (see the README, validation). Switch with switchToTrainingJEC(process).
patJetCorrFactorsUParTAK4v3protoTrainingJEC = patJetCorrFactors.clone(
    src='updatedPatJetsUParTAK4v3protoRaw', primaryVertices='offlineSlimmedPrimaryVertices', payload='AK4PFPuppi',
    levels=['L1FastJet', 'L2Relative', 'L3Absolute'], useRho=True, rho='fixedGridRhoFastjetAll')
updatedPatJetsUParTAK4v3protoTrainingJEC = updatedPatJets.clone(
    jetSource='updatedPatJetsUParTAK4v3protoRaw', jetCorrFactorsSource=['patJetCorrFactorsUParTAK4v3protoTrainingJEC'],
    sort=False, printWarning=False)  # unsorted: index-aligned with the raw jets (TagInfo feature_jets)

pfUnifiedParticleTransformerAK4v3protoTagInfos = _tagInfos.clone(jets='updatedPatJetsUParTAK4v3protoRaw')
pfUnifiedParticleTransformerAK4v3protoJetTags = _jetTags.clone(src='pfUnifiedParticleTransformerAK4v3protoTagInfos')

# declare all the discriminators
_label = 'pfUnifiedParticleTransformerAK4v3protoJetTags:'
# probs
_pfUnifiedParticleTransformerAK4v3protoJetTagsProbs = [_label + flavourInstance(c) for c in FLAVOUR_CLASSES]
_pfUnifiedParticleTransformerAK4v3protoJetTagsCharge = [_label + chargeInstance(c) for c in CHARGE_CLASSES]
# regression and other single outputs (see the JetTags producer)
_pfUnifiedParticleTransformerAK4v3protoJetTagsOther = [_label + n for n in ('ptcorr', 'ptreslow', 'ptreshigh', 'taupi0')] + \
    [_label + kcInstance(kc) for kc in _jetTags.kc_values.value()]
# meta-taggers
_pfUnifiedParticleTransformerAK4v3protoJetTagsMetaDiscrs = [
    'pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags:' + disc.name.value()
    for disc in pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags.discriminators]

_pfUnifiedParticleTransformerAK4v3protoJetTagsAll = (_pfUnifiedParticleTransformerAK4v3protoJetTagsProbs +
                                                     _pfUnifiedParticleTransformerAK4v3protoJetTagsCharge +
                                                     _pfUnifiedParticleTransformerAK4v3protoJetTagsOther +
                                                     _pfUnifiedParticleTransformerAK4v3protoJetTagsMetaDiscrs)

# run from MiniAOD
pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask = cms.Task(
    patJetCorrFactorsUParTAK4v3protoRaw,
    updatedPatJetsUParTAK4v3protoRaw,
    pfUnifiedParticleTransformerAK4v3protoTagInfos,
    pfUnifiedParticleTransformerAK4v3protoJetTags,
    pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags,
)


def switchToTrainingJEC(process):
    """Compute the v3proto features from the training-ntuple jets (JEC re-applied as in the DeepNtuplizer driver)
    instead of the v2-like raw jets. The TagInfos/JetTags stay keyed to the raw jets, so the downstream wiring (and
    every other nano branch) is unchanged. Returns the label of the jet collection the JetTags are keyed to."""
    process.pfUnifiedParticleTransformerAK4v3protoTagInfos.feature_jets = 'updatedPatJetsUParTAK4v3protoTrainingJEC'
    process.pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask.add(
        process.patJetCorrFactorsUParTAK4v3protoTrainingJEC, process.updatedPatJetsUParTAK4v3protoTrainingJEC)
    return 'updatedPatJetsUParTAK4v3protoRaw'
