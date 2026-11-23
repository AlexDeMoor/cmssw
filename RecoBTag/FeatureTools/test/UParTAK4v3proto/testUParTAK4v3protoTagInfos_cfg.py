"""Run the UParT v3proto TagInfo producer on MiniAOD and dump its inputs (phase-3 V0, input closure V2).

    cmsRun testUParTAK4v3protoTagInfos_cfg.py inputFiles=file:ttdilep.root maxEvents=10 \
        outputFile=/eos/user/a/ademoor/UParT_v3_proto/validation/phase3/v3proto_inputs.root

The jets are prepared exactly as UParT v2 receives them from updateJetCollection
(PhysicsTools/PatAlgos/python/tools/jetTools.py:2134-2191): slimmedJetsPuppi with the JEC undone
(patJetCorrFactors with no levels), i.e. raw jets.
"""
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

options = VarParsing("analysis")
options.register("globalTag", "150X_mcRun3_2024_realistic_v2", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "GlobalTag (the MiniAOD and training-ntuple GT of Summer24 MiniAODv6)")
options.register("dumpInputs", True, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                 "write the per-jet model inputs to outputFile (TFileService TTree 'v3protoDump/tree')")
options.register("jetInput", "raw", VarParsing.multiplicity.singleton, VarParsing.varType.string,
                 "raw: jets with the JEC undone, as UParT v2 (default); trainingJEC: L1L2L3 AK4PFPuppi re-applied as in "
                 "the DeepNtuplizer driver (diagnostic for the input closure)")
options.register("numThreads", 1, VarParsing.multiplicity.singleton, VarParsing.varType.int, "threads")
options.setDefault("inputFiles",
                   "file:/afs/cern.ch/work/a/ademoor/Jet_Reco_eff/CMSSW_15_0_2/src/DeepNTuples/DeepNtuplizer/ROOT_samples/ttdilep.root")
options.setDefault("outputFile", "v3proto_inputs.root")
options.setDefault("maxEvents", 10)
options.parseArguments()

from Configuration.Eras.Era_Run3_2024_cff import Run3_2024

process = cms.Process("V3PROTO", Run3_2024)
process.load("Configuration.StandardSequences.Services_cff")
process.load("FWCore.MessageService.MessageLogger_cfi")
process.MessageLogger.cerr.FwkReport.reportEvery = 100
process.load("Configuration.StandardSequences.GeometryRecoDB_cff")
process.load("Configuration.StandardSequences.MagneticField_cff")
process.load("Configuration.StandardSequences.FrontierConditions_GlobalTag_cff")
process.load("TrackingTools.TransientTrack.TransientTrackBuilder_cfi")
from Configuration.AlCa.GlobalTag import GlobalTag

process.GlobalTag = GlobalTag(process.GlobalTag, options.globalTag, "")

process.source = cms.Source("PoolSource", fileNames=cms.untracked.vstring(options.inputFiles))
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))
process.options = cms.untracked.PSet(numberOfThreads=cms.untracked.uint32(options.numThreads),
                                     numberOfStreams=cms.untracked.uint32(0),
                                     wantSummary=cms.untracked.bool(True))

# --- jets as UParT v2 sees them (JEC undone before b-tagging, see jetTools.py)
from PhysicsTools.PatAlgos.recoLayer0.jetCorrFactors_cfi import patJetCorrFactors
from PhysicsTools.PatAlgos.producersLayer1.jetUpdater_cfi import updatedPatJets

process.patJetCorrFactorsV3protoRaw = patJetCorrFactors.clone(
    src="slimmedJetsPuppi", primaryVertices="offlineSlimmedPrimaryVertices", payload="AK4PFchs", levels=[])
process.updatedPatJetsV3protoRaw = updatedPatJets.clone(
    jetSource="slimmedJetsPuppi", jetCorrFactorsSource=["patJetCorrFactorsV3protoRaw"], printWarning=False)

_taggerJets = "updatedPatJetsV3protoRaw"
_extra = []
if options.jetInput == "trainingJEC":
    # DeepNtuplizer UParTv3_1B/DeepNtuplizer.py: updateJetCollection(..., jetCorrections=('AK4PFPuppi',
    # ['L1FastJet', 'L2Relative', 'L3Absolute'], 'None')) -> JEC re-applied on the raw updater output
    process.patJetCorrFactorsV3protoTrainingJEC = patJetCorrFactors.clone(
        src="updatedPatJetsV3protoRaw", primaryVertices="offlineSlimmedPrimaryVertices", payload="AK4PFPuppi",
        levels=["L1FastJet", "L2Relative", "L3Absolute"], useRho=True, rho="fixedGridRhoFastjetAll")
    process.updatedPatJetsV3protoTrainingJEC = updatedPatJets.clone(
        jetSource="updatedPatJetsV3protoRaw", jetCorrFactorsSource=["patJetCorrFactorsV3protoTrainingJEC"],
        printWarning=False)
    _taggerJets = "updatedPatJetsV3protoTrainingJEC"
    _extra = [process.patJetCorrFactorsV3protoTrainingJEC, process.updatedPatJetsV3protoTrainingJEC]
elif options.jetInput != "raw":
    raise ValueError("jetInput must be raw or trainingJEC")

# --- v3proto TagInfos
from RecoBTag.FeatureTools.pfUnifiedParticleTransformerAK4v3protoTagInfos_cfi import \
    pfUnifiedParticleTransformerAK4v3protoTagInfos

process.pfUnifiedParticleTransformerAK4v3protoTagInfos = pfUnifiedParticleTransformerAK4v3protoTagInfos.clone(
    jets=_taggerJets)

process.v3protoTask = cms.Task(process.patJetCorrFactorsV3protoRaw, process.updatedPatJetsV3protoRaw,
                               process.pfUnifiedParticleTransformerAK4v3protoTagInfos, *_extra)

if options.dumpInputs:
    from RecoBTag.FeatureTools.unifiedParticleTransformerAK4v3protoInputDumper_cfi import \
        unifiedParticleTransformerAK4v3protoInputDumper

    process.v3protoDump = unifiedParticleTransformerAK4v3protoInputDumper.clone(
        src="pfUnifiedParticleTransformerAK4v3protoTagInfos")
    process.TFileService = cms.Service("TFileService", fileName=cms.string(options.outputFile))
    process.p = cms.Path(process.v3protoDump, process.v3protoTask)
else:
    process.p = cms.Path(process.pfUnifiedParticleTransformerAK4v3protoTagInfos, process.v3protoTask)
