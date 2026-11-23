// Debug dump of the UParT v3 prototype inputs: one TTree entry per jet with event keys and every model input
// under its DeepNtuplizer branch name (feature names from the generated io_spec index), so the input closure
// (V2) can join jets with the training-format ntuple on (run, lumi, event, raw jet pt, eta) and compare
// feature by feature. Not meant for production: enable it only in validation configs.

#include <string>
#include <vector>

#include "CommonTools/UtilAlgos/interface/TFileService.h"
#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h"
#include "DataFormats/BTauReco/interface/JetTag.h"
#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoTagInfo.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "TTree.h"

namespace {
  // ntuple counter names of the five candidate blocks
  constexpr const char* kCountName[5] = {"n_Cpfcand", "n_Npfcand", "n_sv", "n_v0", "n_Cpfpairs"};
}  // namespace

class UnifiedParticleTransformerAK4v3protoInputDumper : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit UnifiedParticleTransformerAK4v3protoInputDumper(const edm::ParameterSet&);
  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  void beginJob() override;
  void analyze(const edm::Event&, const edm::EventSetup&) override;

  const edm::EDGetTokenT<std::vector<reco::UnifiedParticleTransformerAK4v3protoTagInfo>> src_;
  // optional JetTag scores of the same jets (validation of the ONNX producer), stored as score_<instance>
  std::vector<edm::InputTag> jetTagTags_;
  std::vector<edm::EDGetTokenT<reco::JetTagCollection>> jetTagTokens_;
  std::vector<float> scores_;
  TTree* tree_ = nullptr;

  unsigned int run_ = 0, lumi_ = 0;
  unsigned long long event_ = 0;
  unsigned int jet_index_ = 0;
  float jet_input_pt_ = 0, jet_input_eta_ = 0, jet_input_phi_ = 0;
  int is_filled_ = 0;
  unsigned int n_nonfinite_ = 0;
  unsigned int n_total_[5] = {0, 0, 0, 0, 0};
  unsigned int n_rows_[5] = {0, 0, 0, 0, 0};
  std::vector<float> jet_vals_;
  std::vector<std::vector<float>> blocks_[5];  // [block][feature][row]
};

UnifiedParticleTransformerAK4v3protoInputDumper::UnifiedParticleTransformerAK4v3protoInputDumper(
    const edm::ParameterSet& iConfig)
    : src_(consumes<std::vector<reco::UnifiedParticleTransformerAK4v3protoTagInfo>>(
          iConfig.getParameter<edm::InputTag>("src"))) {
  usesResource("TFileService");
  jetTagTags_ = iConfig.getParameter<std::vector<edm::InputTag>>("jetTags");
  for (const auto& tag : jetTagTags_)
    jetTagTokens_.push_back(consumes<reco::JetTagCollection>(tag));
  scores_.resize(jetTagTags_.size());
  namespace v3 = btagbtvdeep::v3proto;
  jet_vals_.resize(v3::jet::kNFeatures);
  blocks_[0].resize(v3::cpf::kNFeatures);
  blocks_[1].resize(v3::npf::kNFeatures);
  blocks_[2].resize(v3::vtx::kNFeatures);
  blocks_[3].resize(v3::lt::kNFeatures);
  blocks_[4].resize(v3::pair::kNFeatures);
}

void UnifiedParticleTransformerAK4v3protoInputDumper::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("src", edm::InputTag("pfUnifiedParticleTransformerAK4v3protoTagInfos"));
  desc.add<std::vector<edm::InputTag>>("jetTags", {});
  descriptions.add("unifiedParticleTransformerAK4v3protoInputDumper", desc);
}

void UnifiedParticleTransformerAK4v3protoInputDumper::beginJob() {
  namespace v3 = btagbtvdeep::v3proto;
  edm::Service<TFileService> fs;
  tree_ = fs->make<TTree>("tree", "UParT v3proto model inputs, one entry per jet");
  tree_->Branch("run", &run_);
  tree_->Branch("lumi", &lumi_);
  tree_->Branch("event", &event_);
  tree_->Branch("jet_index", &jet_index_);
  tree_->Branch("jet_input_pt", &jet_input_pt_);  // pt of the jet the producer received (v2-like: JEC undone)
  tree_->Branch("jet_input_eta", &jet_input_eta_);
  tree_->Branch("jet_input_phi", &jet_input_phi_);
  tree_->Branch("is_filled", &is_filled_);
  tree_->Branch("n_nonfinite", &n_nonfinite_);
  for (unsigned b = 0; b < 5; ++b) {
    tree_->Branch(kCountName[b], &n_rows_[b]);
    tree_->Branch((std::string(kCountName[b]) + "_total").c_str(), &n_total_[b]);
  }
  for (unsigned k = 0; k < jetTagTags_.size(); ++k)
    tree_->Branch(("score_" + jetTagTags_[k].instance()).c_str(), &scores_[k]);
  for (unsigned f = 0; f < v3::jet::kNFeatures; ++f)
    tree_->Branch(v3::jet::kNames[f], &jet_vals_[f]);
  for (unsigned f = 0; f < v3::cpf::kNFeatures; ++f)
    tree_->Branch(v3::cpf::kNames[f], &blocks_[0][f]);
  for (unsigned f = 0; f < v3::npf::kNFeatures; ++f)
    tree_->Branch(v3::npf::kNames[f], &blocks_[1][f]);
  for (unsigned f = 0; f < v3::vtx::kNFeatures; ++f)
    tree_->Branch(v3::vtx::kNames[f], &blocks_[2][f]);
  for (unsigned f = 0; f < v3::lt::kNFeatures; ++f)
    tree_->Branch(v3::lt::kNames[f], &blocks_[3][f]);
  for (unsigned f = 0; f < v3::pair::kNFeatures; ++f)
    tree_->Branch(v3::pair::kNames[f], &blocks_[4][f]);
}

void UnifiedParticleTransformerAK4v3protoInputDumper::analyze(const edm::Event& iEvent, const edm::EventSetup&) {
  namespace v3 = btagbtvdeep::v3proto;
  edm::Handle<std::vector<reco::UnifiedParticleTransformerAK4v3protoTagInfo>> tagInfos;
  iEvent.getByToken(src_, tagInfos);

  std::vector<edm::Handle<reco::JetTagCollection>> jetTags(jetTagTokens_.size());
  for (unsigned k = 0; k < jetTagTokens_.size(); ++k)
    iEvent.getByToken(jetTagTokens_[k], jetTags[k]);

  run_ = iEvent.id().run();
  lumi_ = iEvent.id().luminosityBlock();
  event_ = iEvent.id().event();

  for (unsigned int j = 0; j < tagInfos->size(); ++j) {
    const auto& ti = tagInfos->at(j);
    const auto& feat = ti.features();
    jet_index_ = j;
    jet_input_pt_ = ti.jet()->pt();
    jet_input_eta_ = ti.jet()->eta();
    jet_input_phi_ = ti.jet()->phi();
    is_filled_ = feat.is_filled;
    for (unsigned k = 0; k < jetTags.size(); ++k)
      scores_[k] = (*jetTags[k])[ti.jet()];
    n_nonfinite_ = feat.n_nonfinite;
    n_total_[0] = feat.n_cpf_total;
    n_total_[1] = feat.n_npf_total;
    n_total_[2] = feat.n_vtx_total;
    n_total_[3] = feat.n_lt_total;
    n_total_[4] = feat.n_pair_seeds;
    n_rows_[0] = feat.n_cpf;
    n_rows_[1] = feat.n_npf;
    n_rows_[2] = feat.n_vtx;
    n_rows_[3] = feat.n_lt;
    n_rows_[4] = feat.n_pair;

    for (unsigned f = 0; f < v3::jet::kNFeatures; ++f)
      jet_vals_[f] = feat.jet_features.size() == v3::jet::kNFeatures ? feat.jet_features[f] : 0.f;

    const std::vector<float>* data[5] = {
        &feat.cpf_features, &feat.npf_features, &feat.vtx_features, &feat.lt_features, &feat.pair_features};
    const unsigned width[5] = {
        v3::cpf::kNFeatures, v3::npf::kNFeatures, v3::vtx::kNFeatures, v3::lt::kNFeatures, v3::pair::kNFeatures};
    for (unsigned b = 0; b < 5; ++b) {
      for (unsigned f = 0; f < width[b]; ++f) {
        auto& col = blocks_[b][f];
        col.resize(n_rows_[b]);
        for (unsigned r = 0; r < n_rows_[b]; ++r)
          col[r] = (*data[b])[r * width[b] + f];
      }
    }
    tree_->Fill();
  }
}

DEFINE_FWK_MODULE(UnifiedParticleTransformerAK4v3protoInputDumper);
