// Verbatim port of DeepNtuplizer src/ChargedCandidateCollector.cc (gitlab cms-btv/DeepNTuples @ 12636f3);
// only include paths and the namespace were changed (sortingClass / TrackInfoBuilder are the v3proto ports).
/*
 * ChargedCandidateCollector.cc
 *
 * See header. The selection/sort code must stay in lockstep with what
 * ntuple_pfCands and ntuple_LT historically did per module: any change here
 * changes the Cpfcan_* slot assignment AND the pairwise seed indices at once.
 */

#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoChargedCandidateCollector.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoHelpers.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoTrackInfoBuilder.h"

#include "DataFormats/Math/interface/deltaR.h"

namespace btagbtvdeep {
  namespace v3proto {

    float mindrsvChargedCand(const pat::PackedCandidate* cand,
                             const std::vector<reco::VertexCompositePtrCandidate>& svs,
                             float jetRadius) {
      float mindr_ = jetRadius;
      for (unsigned int i = 0; i < svs.size(); ++i) {
        if (!cand)
          continue;
        float tempdr_ = reco::deltaR(svs.at(i), *cand);
        if (tempdr_ < mindr_) {
          mindr_ = tempdr_;
        }
      }
      return mindr_;
    }

    std::vector<ChargedCandidate> collectChargedCandidates(const pat::Jet& jet,
                                                           const edm::View<reco::Candidate>* lostTracks,
                                                           const reco::Vertex& pv,
                                                           const std::vector<reco::VertexCompositePtrCandidate>& svs,
                                                           edm::ESHandle<TransientTrackBuilder>& builder,
                                                           const ChargedCandidateCuts& cuts) {
      const math::XYZVector jetDir = jet.momentum().Unit();
      const GlobalVector jetRefTrackDir(jet.px(), jet.py(), jet.pz());
      const float jet_uncorr_pt = jet.correctedJet("Uncorrected").pt();

      TrackInfoBuilder trackinfo(builder);

      std::vector<ChargedCandidate> cands;
      // sort key = position in cands: one flat namespace for both sources
      // (daughter indices and lostTracks indices would collide)
      std::vector<sorting::sortingClass<size_t> > sorted;

      // charged jet daughters first, in daughter order: std::sort is unstable,
      // so the input sequence must reproduce the legacy (LT-less) tie order
      for (unsigned int i = 0; i < jet.numberOfDaughters(); i++) {
        const pat::PackedCandidate* PackedCandidate = dynamic_cast<const pat::PackedCandidate*>(jet.daughter(i));
        if (!PackedCandidate)
          continue;
        if (PackedCandidate->pt() < cuts.minCandidatePt)
          continue;
        if (PackedCandidate->charge() == 0)
          continue;
        // non-collision / junk rejection (tracks far from the PV)
        if (!(std::fabs(PackedCandidate->dxy()) < cuts.maxChargedDxy))
          continue;
        if (!(std::fabs(PackedCandidate->dz()) < cuts.maxChargedDz))
          continue;
        trackinfo.buildTrackInfo(PackedCandidate, jetDir, jetRefTrackDir, pv);
        sorted.push_back(sorting::sortingClass<size_t>(cands.size(),
                                                       trackinfo.getTrackSip2dSig(),
                                                       -mindrsvChargedCand(PackedCandidate, svs, cuts.jetRadius),
                                                       PackedCandidate->pt() / jet_uncorr_pt));
        cands.push_back(ChargedCandidate{jet.daughterPtr(i), PackedCandidate, false});
      }

      // then lostTracks, with the historical ntuple_LT selection
      if (lostTracks) {
        for (size_t i = 0; i < lostTracks->size(); ++i) {
          auto cand = lostTracks->ptrAt(i);
          if (!(reco::deltaR(*cand, jet) < cuts.maxLTDeltaR))
            continue;
          const pat::PackedCandidate* PackedCandidate = dynamic_cast<const pat::PackedCandidate*>(&(*cand));
          if (!PackedCandidate)
            continue;
          if (PackedCandidate->pt() < cuts.minCandidatePt)
            continue;
          // non-collision / far-PU rejection (same cuts as the charged daughters)
          if (!(std::fabs(PackedCandidate->dxy()) < cuts.maxChargedDxy))
            continue;
          if (!(std::fabs(PackedCandidate->dz()) < cuts.maxChargedDz))
            continue;
          // momentum-junk rejection
          if (PackedCandidate->hasTrackDetails() &&
              PackedCandidate->pseudoTrack().ptError() > cuts.maxLTPtErrRel * jet_uncorr_pt)
            continue;
          if (PackedCandidate->charge() == 0)
            continue;
          trackinfo.buildTrackInfo(PackedCandidate, jetDir, jetRefTrackDir, pv);
          sorted.push_back(sorting::sortingClass<size_t>(cands.size(),
                                                         trackinfo.getTrackSip2dSig(),
                                                         -mindrsvChargedCand(PackedCandidate, svs, cuts.jetRadius),
                                                         PackedCandidate->pt() / jet_uncorr_pt));
          cands.push_back(ChargedCandidate{cand, PackedCandidate, true});
        }
      }

      std::sort(sorted.begin(), sorted.end(), sorting::sortingClass<size_t>::compareByABCInv);

      std::vector<ChargedCandidate> out;
      out.reserve(sorted.size());
      for (const auto& s : sorted) {
        out.push_back(cands.at(s.get()));
      }
      return out;
    }

  }  // namespace v3proto
}  // namespace btagbtvdeep
