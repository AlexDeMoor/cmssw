// Verbatim port of DeepNtuplizer src/TrackInfoBuilder.cc:17-78 (gitlab cms-btv/DeepNTuples @ 12636f3).

#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoTrackInfoBuilder.h"

#include "DataFormats/BTauReco/interface/TaggingVariable.h"
#include "DataFormats/GeometryCommonDetAlgo/interface/Measurement1D.h"
#include "DataFormats/Math/interface/deltaR.h"
#include "TrackingTools/IPTools/interface/IPTools.h"
#include "TVector3.h"

namespace btagbtvdeep {
  namespace v3proto {

    void TrackInfoBuilder::buildTrackInfo(const pat::PackedCandidate* PackedCandidate_,
                                          const math::XYZVector& jetDir,
                                          GlobalVector refjetdirection,
                                          const reco::Vertex& pv) {
      TVector3 jetDir3(jetDir.x(), jetDir.y(), jetDir.z());
      if (!PackedCandidate_->hasTrackDetails()) {
        TVector3 trackMom3(
            PackedCandidate_->momentum().x(), PackedCandidate_->momentum().y(), PackedCandidate_->momentum().z());
        trackMomentum_ = PackedCandidate_->p();
        trackEta_ = PackedCandidate_->eta();
        trackEtaRel_ = reco::btau::etaRel(jetDir, PackedCandidate_->momentum());
        trackPtRel_ = trackMom3.Perp(jetDir3);
        trackPPar_ = jetDir.Dot(PackedCandidate_->momentum());
        trackDeltaR_ = reco::deltaR(PackedCandidate_->momentum(), jetDir);
        trackPtRatio_ = trackMom3.Perp(jetDir3) / PackedCandidate_->p();
        trackPParRatio_ = jetDir.Dot(PackedCandidate_->momentum()) / PackedCandidate_->p();
        trackSip2dVal_ = 0.;
        trackSip2dSig_ = 0.;
        trackSip3dVal_ = 0.;
        trackSip3dSig_ = 0.;
        trackJetDecayLen_ = 0.;
        trackJetDistVal_ = 0.;
        trackJetDistSig_ = 0.;
        // no track details: invalidate the cached transient track so a
        // previous candidate's track can never be returned by getTTrack()   (DN fix 1af1c7e)
        ttrack_ = reco::TransientTrack();
        return;
      }

      const reco::Track& PseudoTrack = PackedCandidate_->pseudoTrack();

      reco::TransientTrack transientTrack;
      transientTrack = builder->build(PseudoTrack);
      Measurement1D meas_ip2d = IPTools::signedTransverseImpactParameter(transientTrack, refjetdirection, pv).second;
      Measurement1D meas_ip3d = IPTools::signedImpactParameter3D(transientTrack, refjetdirection, pv).second;
      Measurement1D jetdist = IPTools::jetTrackDistance(transientTrack, refjetdirection, pv).second;
      Measurement1D decayl = IPTools::signedDecayLength3D(transientTrack, refjetdirection, pv).second;
      const math::XYZVector& trackMom = PseudoTrack.momentum();  // DN takes a copy; same values
      double trackMag = std::sqrt(trackMom.Mag2());
      TVector3 trackMom3(trackMom.x(), trackMom.y(), trackMom.z());

      trackMomentum_ = std::sqrt(trackMom.Mag2());
      trackEta_ = trackMom.Eta();
      trackEtaRel_ = reco::btau::etaRel(jetDir, trackMom);
      trackPtRel_ = trackMom3.Perp(jetDir3);
      trackPPar_ = jetDir.Dot(trackMom);
      trackDeltaR_ = reco::deltaR(trackMom, jetDir);
      trackPtRatio_ = trackMom3.Perp(jetDir3) / trackMag;
      trackPParRatio_ = jetDir.Dot(trackMom) / trackMag;

      trackSip2dVal_ = (meas_ip2d.value());
      trackSip2dSig_ = (meas_ip2d.significance());
      trackSip3dVal_ = (meas_ip3d.value());
      trackSip3dSig_ = meas_ip3d.significance();

      trackJetDecayLen_ = decayl.value();
      trackJetDistVal_ = jetdist.value();
      trackJetDistSig_ = jetdist.significance();

      ttrack_ = transientTrack;
    }

  }  // namespace v3proto
}  // namespace btagbtvdeep
