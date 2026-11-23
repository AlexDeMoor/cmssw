#ifndef DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatures_h
#define DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatures_h

// Per-jet inputs of the UParT v3 prototype (v3proto), exactly as the model expects them:
// raw DeepNtuplizer-encoded values (offsets and clamps applied), no normalisation.
//
// Each block is stored row-major: row r, feature f is at [r * kNFeatures + f], with the feature
// order of DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h
// (generated from the model's io_spec.json). Rows are in model order (the DeepNtuplizer sort)
// and already truncated to the configured caps; an empty block has 0 rows here (the ONNX
// producer supplies the single zero row the model needs).

#include <vector>

namespace btagbtvdeep {

  class UnifiedParticleTransformerAK4v3protoFeatures {
  public:
    bool is_filled = true;

    std::vector<float> jet_features;   // v3proto::jet::kNFeatures values
    std::vector<float> cpf_features;   // n_cpf  * v3proto::cpf::kNFeatures
    std::vector<float> npf_features;   // n_npf  * v3proto::npf::kNFeatures
    std::vector<float> vtx_features;   // n_vtx  * v3proto::vtx::kNFeatures
    std::vector<float> lt_features;    // n_lt   * v3proto::lt::kNFeatures  (V0 candidates)
    std::vector<float> pair_features;  // n_pair * v3proto::pair::kNFeatures

    // stored rows (after truncation)
    unsigned int n_cpf = 0;
    unsigned int n_npf = 0;
    unsigned int n_vtx = 0;
    unsigned int n_lt = 0;
    unsigned int n_pair = 0;

    // candidates passing the selection before truncation (diagnostics, cf. the ntuple counters)
    unsigned int n_cpf_total = 0;
    unsigned int n_npf_total = 0;
    unsigned int n_vtx_total = 0;
    unsigned int n_lt_total = 0;
    unsigned int n_pair_seeds = 0;

    // number of non-finite values that survived the DeepNtuplizer guards and were replaced by 0
    unsigned int n_nonfinite = 0;
  };

}  // namespace btagbtvdeep

#endif  // DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatures_h
