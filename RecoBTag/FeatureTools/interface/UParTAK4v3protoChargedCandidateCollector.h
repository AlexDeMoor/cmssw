// Verbatim port of DeepNtuplizer interface/ChargedCandidateCollector.h (gitlab cms-btv/DeepNTuples @ 12636f3);
// only the include guard and the namespace (deepntuples -> btagbtvdeep::v3proto) were changed.
/*
 * ChargedCandidateCollector.h
 *
 * Shared builder of the unified charged-candidate list (charged jet
 * constituents + lostTracks in the jet cone), jointly SIP2D-sorted.
 * Used by ntuple_pfCands AND ntuple_pairwise: the rank in the returned
 * list is both the Cpfcan_* storage slot and the pairwise seed index, so
 * pair_idx1/2 keep indexing the Cpfcan_* arrays by construction.
 */

#ifndef RecoBTag_FeatureTools_UParTAK4v3protoChargedCandidateCollector_h
#define RecoBTag_FeatureTools_UParTAK4v3protoChargedCandidateCollector_h

#include <vector>

#include "DataFormats/PatCandidates/interface/Jet.h"
#include "DataFormats/PatCandidates/interface/PackedCandidate.h"
#include "DataFormats/Candidate/interface/Candidate.h"
#include "DataFormats/Candidate/interface/VertexCompositePtrCandidate.h"
#include "DataFormats/Common/interface/View.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "FWCore/Framework/interface/ESHandle.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"

namespace btagbtvdeep {
  namespace v3proto {

    struct ChargedCandidate {
      reco::CandidatePtr ptr;            // daughterPtr(i) (packedPFCandidates) or lostTracks ptrAt(i)
      const pat::PackedCandidate* cand;  // cached cast, never null in the returned list
      bool isLostTrack;
    };

    struct ChargedCandidateCuts {
      float minCandidatePt;
      float maxLTDeltaR;
      float maxLTPtErrRel;  // * jet_uncorr_pt
      float jetRadius;      // mindrsv start value
      // |dxy|, |dz| upper bounds [cm] for BOTH sources (charged daughters and
      // lostTracks); defaulted so a call site that omits them cannot silently
      // reject every candidate
      float maxChargedDxy = 30.f;
      float maxChargedDz = 30.f;
    };

    // min deltaR between the candidate and any SV, starting at jetRadius
    // (same semantics as the former per-module mindrsvpfcand/mindrsvltcand)
    float mindrsvChargedCand(const pat::PackedCandidate* cand,
                             const std::vector<reco::VertexCompositePtrCandidate>& svs,
                             float jetRadius);

    // Unified charged list: charged jet daughters (pt, |dxy|, |dz| cuts) followed by
    // lostTracks passing the LT selection (dR cone, pt, |dxy|, |dz|, ptError), all
    // sorted together by (SIP2D sig, -min dR to SV, pt fraction) descending.
    // lostTracks == nullptr disables the merge (bit-identical legacy list).
    // Returns the FULL sorted list; callers apply their own caps.
    std::vector<ChargedCandidate> collectChargedCandidates(const pat::Jet& jet,
                                                           const edm::View<reco::Candidate>* lostTracks,
                                                           const reco::Vertex& pv,
                                                           const std::vector<reco::VertexCompositePtrCandidate>& svs,
                                                           edm::ESHandle<TransientTrackBuilder>& builder,
                                                           const ChargedCandidateCuts& cuts);

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif /* RecoBTag_FeatureTools_UParTAK4v3protoChargedCandidateCollector_h */
