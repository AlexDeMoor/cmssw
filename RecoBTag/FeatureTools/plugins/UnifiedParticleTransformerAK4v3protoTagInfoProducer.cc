// TagInfo producer for the UParT v3 prototype (v3proto).
//
// Module structure, jet handling (min_jet_pt / max_jet_eta -> is_filled=false, empty output without a PV)
// and the TagInfo container follow UnifiedParticleTransformerAK4TagInfoProducer (UParT v2). The FEATURES do
// not: they are a verbatim port of the DeepNtuplizer code that wrote the training ntuples (commit 12636f3),
// see RecoBTag/FeatureTools/interface/UParTAK4v3protoFeatureBuilder.h and
// RecoBTag/ONNXRuntime/README_UParTAK4v3proto.md. PUPPI weights are the stored MiniAOD ones (no ValueMap),
// as in the training.

#include <cmath>
#include <memory>
#include <vector>

#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoTagInfo.h"
#include "DataFormats/Candidate/interface/VertexCompositePtrCandidate.h"
#include "DataFormats/PatCandidates/interface/Jet.h"
#include "DataFormats/PatCandidates/interface/Tau.h"
#include "DataFormats/VertexReco/interface/VertexFwd.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/Utilities/interface/ESGetToken.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoFeatureBuilder.h"
#include "TrackingTools/Records/interface/TransientTrackRecord.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"

class UnifiedParticleTransformerAK4v3protoTagInfoProducer : public edm::stream::EDProducer<> {
public:
  explicit UnifiedParticleTransformerAK4v3protoTagInfoProducer(const edm::ParameterSet&);
  ~UnifiedParticleTransformerAK4v3protoTagInfoProducer() override = default;

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);

private:
  typedef std::vector<reco::UnifiedParticleTransformerAK4v3protoTagInfo> TagInfoCollection;
  typedef reco::VertexCompositePtrCandidateCollection SVCollection;

  void produce(edm::Event&, const edm::EventSetup&) override;

  static btagbtvdeep::v3proto::FeatureBuilderConfig makeConfig(const edm::ParameterSet&);

  const double min_jet_pt_;
  const double max_jet_eta_;

  const edm::EDGetTokenT<edm::View<reco::Jet>> jet_token_;
  // optional: compute the features from another version of the same jets (same order and size, e.g. the
  // training-ntuple JEC), while the TagInfos stay keyed to `jets`
  const bool use_feature_jets_;
  edm::EDGetTokenT<edm::View<reco::Jet>> feature_jet_token_;
  const edm::EDGetTokenT<reco::VertexCollection> vtx_token_;
  const edm::EDGetTokenT<SVCollection> sv_token_;
  std::vector<edm::EDGetTokenT<SVCollection>> v0_tokens_;
  const edm::EDGetTokenT<edm::View<reco::Candidate>> lt_token_;
  const edm::EDGetTokenT<std::vector<pat::Tau>> tau_token_;
  const edm::ESGetToken<TransientTrackBuilder, TransientTrackRecord> track_builder_token_;

  btagbtvdeep::v3proto::FeatureBuilder builder_;
  std::vector<reco::VertexCompositePtrCandidate> v0Merged_;
};

btagbtvdeep::v3proto::FeatureBuilderConfig UnifiedParticleTransformerAK4v3protoTagInfoProducer::makeConfig(
    const edm::ParameterSet& iConfig) {
  btagbtvdeep::v3proto::FeatureBuilderConfig cfg;
  // same value, two types: DeepNtuplizer keeps the cone as float in ntuple_pfCands and as double in ntuple_SV/V0
  cfg.jetradius = iConfig.getParameter<double>("jet_radius");
  cfg.jetR = iConfig.getParameter<double>("jet_radius");
  cfg.minCandidatePt = iConfig.getParameter<double>("min_candidate_pt");
  cfg.maxLTDeltaR = iConfig.getParameter<double>("max_lt_delta_r");
  cfg.maxLTPtErrRel = iConfig.getParameter<double>("max_lt_pt_err_over_jet_pt");
  cfg.maxChargedDxy = iConfig.getParameter<double>("max_charged_dxy");
  cfg.maxChargedDz = iConfig.getParameter<double>("max_charged_dz");
  cfg.includeLostTracks = iConfig.getParameter<bool>("include_lost_tracks");
  cfg.maxCpf = iConfig.getParameter<unsigned int>("max_cpf");
  cfg.maxNpf = iConfig.getParameter<unsigned int>("max_npf");
  cfg.maxVtx = iConfig.getParameter<unsigned int>("max_vtx");
  cfg.maxLt = iConfig.getParameter<unsigned int>("max_lt");
  cfg.maxPairSeeds = iConfig.getParameter<unsigned int>("max_pair_seeds");
  return cfg;
}

UnifiedParticleTransformerAK4v3protoTagInfoProducer::UnifiedParticleTransformerAK4v3protoTagInfoProducer(
    const edm::ParameterSet& iConfig)
    : min_jet_pt_(iConfig.getParameter<double>("min_jet_pt")),
      max_jet_eta_(iConfig.getParameter<double>("max_jet_eta")),
      jet_token_(consumes<edm::View<reco::Jet>>(iConfig.getParameter<edm::InputTag>("jets"))),
      use_feature_jets_(!iConfig.getParameter<edm::InputTag>("feature_jets").label().empty()),
      vtx_token_(consumes<reco::VertexCollection>(iConfig.getParameter<edm::InputTag>("vertices"))),
      sv_token_(consumes<SVCollection>(iConfig.getParameter<edm::InputTag>("secondary_vertices"))),
      lt_token_(consumes<edm::View<reco::Candidate>>(iConfig.getParameter<edm::InputTag>("losttracks"))),
      tau_token_(consumes<std::vector<pat::Tau>>(iConfig.getParameter<edm::InputTag>("taus"))),
      track_builder_token_(
          esConsumes<TransientTrackBuilder, TransientTrackRecord>(edm::ESInputTag("", "TransientTrackBuilder"))),
      builder_(makeConfig(iConfig)) {
  if (use_feature_jets_)
    feature_jet_token_ = consumes<edm::View<reco::Jet>>(iConfig.getParameter<edm::InputTag>("feature_jets"));
  for (const edm::InputTag& tag : iConfig.getParameter<std::vector<edm::InputTag>>("v0s"))
    v0_tokens_.push_back(consumes<SVCollection>(tag));
  produces<TagInfoCollection>();
}

void UnifiedParticleTransformerAK4v3protoTagInfoProducer::fillDescriptions(
    edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("jets", edm::InputTag("slimmedJetsPuppi"));
  // empty: features from `jets`. Otherwise the same jets in the same order with another JEC (e.g. the training-ntuple
  // JEC, for bit-exact inputs); checked jet by jet (same uncorrected p4)
  desc.add<edm::InputTag>("feature_jets", edm::InputTag(""));
  desc.add<edm::InputTag>("vertices", edm::InputTag("offlineSlimmedPrimaryVertices"));
  desc.add<edm::InputTag>("secondary_vertices", edm::InputTag("slimmedSecondaryVertices"));
  desc.add<std::vector<edm::InputTag>>(
      "v0s", {edm::InputTag("slimmedKshortVertices"), edm::InputTag("slimmedLambdaVertices")});
  desc.add<edm::InputTag>("losttracks", edm::InputTag("lostTracks"));
  desc.add<edm::InputTag>("taus", edm::InputTag("slimmedTaus"));
  // DeepNtuplizer production parameters (do not change without retraining)
  desc.add<double>("jet_radius", 0.4);
  desc.add<double>("min_candidate_pt", 0.1);
  desc.add<double>("max_lt_delta_r", 0.2);
  desc.add<double>("max_lt_pt_err_over_jet_pt", 0.1);
  desc.add<double>("max_charged_dxy", 30.);
  desc.add<double>("max_charged_dz", 30.);
  desc.add<bool>("include_lost_tracks", true);
  // rows kept per block: the trained maxima (b-hive kept the first N rows of the ntuple order)
  desc.add<unsigned int>("max_cpf", 32);
  desc.add<unsigned int>("max_npf", 20);
  desc.add<unsigned int>("max_vtx", 6);
  desc.add<unsigned int>("max_lt", 6);
  desc.add<unsigned int>("max_pair_seeds", 25);
  // jet selection, as UParT v2
  desc.add<double>("min_jet_pt", 0.0);
  desc.add<double>("max_jet_eta", 2.5);
  descriptions.add("pfUnifiedParticleTransformerAK4v3protoTagInfos", desc);
}

void UnifiedParticleTransformerAK4v3protoTagInfoProducer::produce(edm::Event& iEvent, const edm::EventSetup& iSetup) {
  auto output_tag_infos = std::make_unique<TagInfoCollection>();

  edm::Handle<edm::View<reco::Jet>> jets;
  iEvent.getByToken(jet_token_, jets);

  edm::Handle<reco::VertexCollection> vtxs;
  iEvent.getByToken(vtx_token_, vtxs);
  if (vtxs->empty()) {
    // as UParT v2 (and the DeepNtuplizer, which skips such events): empty TagInfos without a primary vertex
    iEvent.put(std::move(output_tag_infos));
    return;
  }
  const auto& pv = vtxs->at(0);

  edm::Handle<SVCollection> svs;
  iEvent.getByToken(sv_token_, svs);

  v0Merged_.clear();
  for (const auto& token : v0_tokens_) {
    edm::Handle<SVCollection> v0Handle;
    iEvent.getByToken(token, v0Handle);
    v0Merged_.insert(v0Merged_.end(), v0Handle->begin(), v0Handle->end());
  }

  edm::Handle<edm::View<reco::Candidate>> lts;
  iEvent.getByToken(lt_token_, lts);

  edm::Handle<std::vector<pat::Tau>> taus;
  iEvent.getByToken(tau_token_, taus);

  edm::ESHandle<TransientTrackBuilder> track_builder = iSetup.getHandle(track_builder_token_);

  builder_.setEvent(pv, *svs, v0Merged_, lts.product(), *taus, track_builder);

  edm::Handle<edm::View<reco::Jet>> featureJets;
  if (use_feature_jets_) {
    iEvent.getByToken(feature_jet_token_, featureJets);
    if (featureJets->size() != jets->size())
      throw cms::Exception("InvalidInput")
          << "feature_jets (" << featureJets->size() << ") and jets (" << jets->size() << ") differ in size";
  }

  for (std::size_t jet_n = 0; jet_n < jets->size(); jet_n++) {
    btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures features;

    const auto& jet = jets->at(jet_n);
    if (jet.pt() < min_jet_pt_) {
      features.is_filled = false;
    }
    if (std::abs(jet.eta()) > max_jet_eta_) {
      features.is_filled = false;
    }
    edm::RefToBase<reco::Jet> jet_ref(jets, jet_n);

    if (features.is_filled) {
      const auto* pat_jet = dynamic_cast<const pat::Jet*>(use_feature_jets_ ? &featureJets->at(jet_n) : &jet);
      if (!pat_jet)
        throw cms::Exception("InvalidInput") << "UnifiedParticleTransformerAK4v3protoTagInfoProducer needs pat::Jet "
                                                "input (correctedJet(\"Uncorrected\") "
                                                "and PackedCandidate daughters, as in the training ntuples)";
      if (use_feature_jets_) {
        // the two collections must hold the same jet at the same index (unsorted updater of `jets`)
        // (same constituents; the uncorrected p4 agrees up to the rounding of undoing/re-applying the JEC)
        const auto* key_jet = dynamic_cast<const pat::Jet*>(&jet);
        const bool same =
            key_jet && key_jet->numberOfDaughters() == pat_jet->numberOfDaughters() &&
            (key_jet->numberOfDaughters() == 0 || key_jet->daughterPtr(0) == pat_jet->daughterPtr(0)) &&
            std::abs(key_jet->correctedP4("Uncorrected").pt() - pat_jet->correctedP4("Uncorrected").pt()) <=
                1e-5 * key_jet->correctedP4("Uncorrected").pt();
        if (!same)
          throw cms::Exception("InvalidInput") << "feature_jets[" << jet_n << "] is not the same jet as jets[" << jet_n
                                               << "] (feature_jets must be an unsorted update of jets)";
      }
      builder_.build(*pat_jet, features);
    }
    output_tag_infos->emplace_back(features, jet_ref);
  }

  iEvent.put(std::move(output_tag_infos));
}

DEFINE_FWK_MODULE(UnifiedParticleTransformerAK4v3protoTagInfoProducer);
