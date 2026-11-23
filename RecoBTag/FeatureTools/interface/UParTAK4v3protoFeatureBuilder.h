#ifndef RecoBTag_FeatureTools_UParTAK4v3protoFeatureBuilder_h
#define RecoBTag_FeatureTools_UParTAK4v3protoFeatureBuilder_h

// Builds the six UParT v3 prototype input blocks for one jet, porting the DeepNtuplizer modules that
// wrote the training ntuples (gitlab cms-btv/DeepNTuples @ 12636f3):
//   jet  <- src/ntuple_JetInfo.cc      cpf/npf <- src/ntuple_pfCands.cc (+ ChargedCandidateCollector)
//   vtx  <- src/ntuple_SV.cc           lt      <- src/ntuple_V0.cc        pair <- src/ntuple_pairwise.cc
// Event-level work that DeepNtuplizer repeats for every jet (full-collection SV/V0 sorts, tau signal
// candidates, SV-daughter map, V0 hypothesis map) is done once per event in setEvent(); the inputs and the
// deterministic algorithms are the same, so the per-jet results are identical.

#include <map>
#include <set>
#include <utility>
#include <vector>

#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatures.h"
#include "DataFormats/Candidate/interface/VertexCompositePtrCandidate.h"
#include "DataFormats/Common/interface/View.h"
#include "DataFormats/Math/interface/LorentzVector.h"
#include "DataFormats/PatCandidates/interface/Jet.h"
#include "DataFormats/PatCandidates/interface/Tau.h"
#include "DataFormats/Provenance/interface/ProductID.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "FWCore/Framework/interface/ESHandle.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"

namespace btagbtvdeep {
  namespace v3proto {

    struct FeatureBuilderConfig {
      // DeepNtuplizer production values (python/DeepNtuplizer_cfi.py and UParTv3_1B/DeepNtuplizer.py)
      float jetradius = 0.4;          // ntuple_pfCands::jetradius_ (float): mindrsv start, collector jetRadius
      double jetR = 0.4;              // ntuple_SV/ntuple_V0 jetR() (double): SV/V0 cone
      float minCandidatePt = 0.1;     // minCandidatePt (stored as float in the modules)
      float maxLTDeltaR = 0.2;        // maxLTDeltaR
      float maxLTPtErrRel = 0.1;      // maxLTPtErrOverJetPt
      float maxChargedDxy = 30.;      // maxChargedDxy
      float maxChargedDz = 30.;       // maxChargedDz
      bool includeLostTracks = true;  // includeLostTracksInCpf (mergeLT)
      // rows kept per block (b-hive kept the first N of the ntuple order; trained maxima by default)
      unsigned int maxCpf = 32;
      unsigned int maxNpf = 20;
      unsigned int maxVtx = 6;
      unsigned int maxLt = 6;
      unsigned int maxPairSeeds = 25;  // ntuple_pairwise::max_pair_seeds_
    };

    class FeatureBuilder {
    public:
      explicit FeatureBuilder(const FeatureBuilderConfig& cfg) : cfg_(cfg) {}

      // v0s: merged V0 list, slimmedKshortVertices then slimmedLambdaVertices (DN plugins/DeepNtuplizer.cc:286-290)
      void setEvent(const reco::Vertex& pv,
                    const std::vector<reco::VertexCompositePtrCandidate>& svs,
                    const std::vector<reco::VertexCompositePtrCandidate>& v0s,
                    const edm::View<reco::Candidate>* lostTracks,
                    const std::vector<pat::Tau>& taus,
                    const edm::ESHandle<TransientTrackBuilder>& builder);

      void build(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& features);

    private:
      typedef std::pair<edm::ProductID, unsigned int> DauKey;
      typedef std::pair<DauKey, DauKey> DauPairKey;

      void fillJet(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const;
      void fillCharged(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f);
      void fillNeutral(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f);
      void fillSV(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const;
      void fillV0(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const;
      static unsigned int sanitize(std::vector<float>& v);

      FeatureBuilderConfig cfg_;

      // per event
      const reco::Vertex* pv_ = nullptr;
      const std::vector<reco::VertexCompositePtrCandidate>* svs_ = nullptr;
      const edm::View<reco::Candidate>* lostTracks_ = nullptr;
      edm::ESHandle<TransientTrackBuilder> builder_;
      std::vector<math::XYZTLorentzVector> tau_pfcandidates_;
      std::map<std::pair<edm::ProductID, unsigned int>, size_t> svDaughterMap_;
      std::vector<reco::VertexCompositePtrCandidate> svsSorted_;
      std::vector<reco::VertexCompositePtrCandidate> v0sSorted_;
      std::map<DauPairKey, std::set<int> > pairHypotheses_;
    };

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif
