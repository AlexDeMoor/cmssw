"""Run the full UParT v3proto chain (raw jets -> TagInfos -> JetTags -> discriminators) on MiniAOD and dump the
inputs together with every published score, for the producer-level closure (python ORT on the same tensors)
and the timing check.

    cmsRun testUParTAK4v3protoJetTags_cfg.py inputFiles=file:ttdilep.root maxEvents=200 outputFile=dump.root
"""
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

options = VarParsing("analysis")
options.register("globalTag", "150X_mcRun3_2024_realistic_v2", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "GlobalTag")
options.register("dumpInputs", True, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                 "write inputs and scores to outputFile")
options.register("jetInput", "raw", VarParsing.multiplicity.singleton, VarParsing.varType.string,
                 "raw (v2-like default) or trainingJEC (features from the training-ntuple JEC jets)")
options.register("numThreads", 1, VarParsing.multiplicity.singleton, VarParsing.varType.int, "threads")
options.register("maxBatch", 1, VarParsing.multiplicity.singleton, VarParsing.varType.int,
                 "max_batch_size of the v3proto JetTags producer (1 = per-jet, the default)")
options.setDefault("inputFiles",
                   "file:/afs/cern.ch/work/a/ademoor/Jet_Reco_eff/CMSSW_15_0_2/src/DeepNTuples/DeepNtuplizer/ROOT_samples/ttdilep.root")
options.setDefault("outputFile", "v3proto_scores.root")
options.setDefault("maxEvents", 100)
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

process.load("RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff")
process.pfUnifiedParticleTransformerAK4v3protoJetTags.max_batch_size = options.maxBatch
if options.jetInput == "trainingJEC":
    from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff import switchToTrainingJEC
    switchToTrainingJEC(process)
elif options.jetInput != "raw":
    raise ValueError("jetInput must be raw or trainingJEC")
from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff import \
    _pfUnifiedParticleTransformerAK4v3protoJetTagsAll as _all

if options.dumpInputs:
    from RecoBTag.FeatureTools.unifiedParticleTransformerAK4v3protoInputDumper_cfi import \
        unifiedParticleTransformerAK4v3protoInputDumper

    process.v3protoDump = unifiedParticleTransformerAK4v3protoInputDumper.clone(
        src="pfUnifiedParticleTransformerAK4v3protoTagInfos",
        jetTags=[cms.InputTag(*t.split(":")) for t in _all])
    process.TFileService = cms.Service("TFileService", fileName=cms.string(options.outputFile))
    process.p = cms.Path(process.v3protoDump, process.pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask)
else:
    process.p = cms.Path(process.pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags,
                         process.pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask)
