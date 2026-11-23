#ifndef RecoBTag_FeatureTools_UParTAK4v3protoTrackInfoBuilder_h
#define RecoBTag_FeatureTools_UParTAK4v3protoTrackInfoBuilder_h

// Verbatim port of DeepNtuplizer interface/TrackInfoBuilder.h (gitlab cms-btv/DeepNTuples @ 12636f3),
// including the stale-transient-track fix (commit 1af1c7e). Differs from btagbtvdeep::TrackInfoBuilder
// (getTrackMomentum/getTrackEta/getTTrack, float members): do not interchange them.

#include "DataFormats/GeometryVector/interface/GlobalVector.h"
#include "DataFormats/PatCandidates/interface/PackedCandidate.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "FWCore/Framework/interface/ESHandle.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"

namespace btagbtvdeep {
  namespace v3proto {

    class TrackInfoBuilder {
    public:
      TrackInfoBuilder(edm::ESHandle<TransientTrackBuilder>& build)
          : builder(build),
            trackMomentum_(0),
            trackEta_(0),
            trackEtaRel_(0),
            trackPtRel_(0),
            trackPPar_(0),
            trackDeltaR_(0),
            trackPtRatio_(0),
            trackPParRatio_(0),
            trackSip2dVal_(0),
            trackSip2dSig_(0),
            trackSip3dVal_(0),
            trackSip3dSig_(0),
            trackJetDecayLen_(0),
            trackJetDistVal_(0),
            trackJetDistSig_(0),
            ttrack_() {}

      void buildTrackInfo(const pat::PackedCandidate* PackedCandidate_,
                          const math::XYZVector& jetDir,
                          GlobalVector refjetdirection,
                          const reco::Vertex& pv);

      const float& getTrackDeltaR() const { return trackDeltaR_; }
      const float& getTrackEta() const { return trackEta_; }
      const float& getTrackEtaRel() const { return trackEtaRel_; }
      const float& getTrackJetDecayLen() const { return trackJetDecayLen_; }
      const float& getTrackJetDistSig() const { return trackJetDistSig_; }
      const float& getTrackJetDistVal() const { return trackJetDistVal_; }
      const float& getTrackMomentum() const { return trackMomentum_; }
      const float& getTrackPPar() const { return trackPPar_; }
      const float& getTrackPParRatio() const { return trackPParRatio_; }
      const float& getTrackPtRatio() const { return trackPtRatio_; }
      const float& getTrackPtRel() const { return trackPtRel_; }
      const float& getTrackSip2dSig() const { return trackSip2dSig_; }
      const float& getTrackSip2dVal() const { return trackSip2dVal_; }
      const float& getTrackSip3dSig() const { return trackSip3dSig_; }
      const float& getTrackSip3dVal() const { return trackSip3dVal_; }
      const reco::TransientTrack getTTrack() const { return ttrack_; }

    private:
      edm::ESHandle<TransientTrackBuilder>& builder;

      float trackMomentum_;
      float trackEta_;
      float trackEtaRel_;
      float trackPtRel_;
      float trackPPar_;
      float trackDeltaR_;
      float trackPtRatio_;
      float trackPParRatio_;
      float trackSip2dVal_;
      float trackSip2dSig_;
      float trackSip3dVal_;
      float trackSip3dSig_;

      float trackJetDecayLen_;
      float trackJetDistVal_;
      float trackJetDistSig_;
      reco::TransientTrack ttrack_;
    };

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif
