"""V5 timing: UParT v3proto vs UParT v2 (re-run from MiniAOD through updateJetCollection, as nano does when
nanoAOD_addUnifiedParTAK4Tag_switch is on), same jobs, same events, one thread; per-module times from the
framework TimeReport (wantSummary).

    cmsRun testTiming_cfg.py maxEvents=300
"""
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

options = VarParsing("analysis")
options.register("globalTag", "150X_mcRun3_2024_realistic_v2", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "GlobalTag")
options.register("maxBatch", 1, VarParsing.multiplicity.singleton, VarParsing.varType.int,
                 "max_batch_size of the v3proto JetTags producer (1 = per-jet, the default)")
options.setDefault("inputFiles",
                   "file:/afs/cern.ch/work/a/ademoor/Jet_Reco_eff/CMSSW_15_0_2/src/DeepNTuples/DeepNtuplizer/ROOT_samples/ttdilep.root")
options.setDefault("maxEvents", 300)
options.parseArguments()

from Configuration.Eras.Era_Run3_2024_cff import Run3_2024

process = cms.Process("TIMING", Run3_2024)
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
process.options = cms.untracked.PSet(numberOfThreads=cms.untracked.uint32(1), numberOfStreams=cms.untracked.uint32(1),
                                     wantSummary=cms.untracked.bool(True))

# UParT v2 exactly as nano re-runs it (jetsAK4_Puppi_cff.nanoAOD_addDeepInfoAK4)
from PhysicsTools.PatAlgos.tools.jetTools import updateJetCollection
from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4_cff import _pfUnifiedParticleTransformerAK4JetTagsAll

updateJetCollection(process, jetSource=cms.InputTag("slimmedJetsPuppi"),
                    jetCorrections=("AK4PFPuppi", cms.vstring(["L2Relative", "L3Absolute"]), "None"),
                    btagDiscriminators=_pfUnifiedParticleTransformerAK4JetTagsAll, postfix="PuppiV2Timing",
                    printWarning=False)

# UParT v3proto
process.load("RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff")
process.pfUnifiedParticleTransformerAK4v3protoJetTags.max_batch_size = options.maxBatch

from PhysicsTools.PatAlgos.tools.helpers import getPatAlgosToolsTask

process.p = cms.Path(process.selectedUpdatedPatJetsPuppiV2Timing *
                     process.pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags,
                     getPatAlgosToolsTask(process), process.pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask)
