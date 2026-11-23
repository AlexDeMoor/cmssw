"""V1 model closure: run the export's test vectors through CMSSW's ONNXRuntime and compare with the stored outputs.

    python3 -I npz_to_json.py <export>/test_vectors.npz <export>/io_spec.json test_vectors.json
    CMSSW_SEARCH_PATH=<model data dir>:$CMSSW_SEARCH_PATH \
        cmsRun testModelClosure_cfg.py vectors=test_vectors.json summary=v1_summary.json
"""
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

options = VarParsing("analysis")
options.register("vectors", "test_vectors.json", VarParsing.multiplicity.singleton, VarParsing.varType.string,
                 "JSON test vectors (npz_to_json.py)")
options.register("summary", "v1_model_closure.json", VarParsing.multiplicity.singleton, VarParsing.varType.string,
                 "JSON summary output")
options.register("modelPath", "RecoBTag/Combined/data/UParTAK4/PUPPI/V02proto/UParTAK4_v3proto.onnx",
                 VarParsing.multiplicity.singleton, VarParsing.varType.string, "FileInPath of the model")
options.parseArguments()

process = cms.Process("V1CLOSURE")
process.load("FWCore.MessageService.MessageLogger_cfi")
process.source = cms.Source("EmptySource")
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(1))
process.closure = cms.EDAnalyzer("UParTAK4v3protoModelClosure",
                                 model_path=cms.FileInPath(options.modelPath),
                                 vectors=cms.string(options.vectors),
                                 summary=cms.string(options.summary),
                                 atol=cms.double(1e-5),
                                 rtol=cms.double(1e-4))
process.p = cms.Path(process.closure)
