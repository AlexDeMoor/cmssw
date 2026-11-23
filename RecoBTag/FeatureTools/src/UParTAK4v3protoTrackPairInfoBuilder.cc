// Verbatim port of DeepNtuplizer src/TrackPairInfoBuilder.cc (gitlab cms-btv/DeepNTuples @ 12636f3);
// only the include path and the namespace were changed. Line numbers in comments elsewhere refer to the DN file.
#include "DataFormats/Candidate/interface/Candidate.h"
#include "DataFormats/Candidate/interface/VertexCompositePtrCandidate.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "TrackingTools/TransientTrack/interface/TransientTrackBuilder.h"
#include "TrackingTools/Records/interface/TransientTrackRecord.h"
#include "DataFormats/Math/interface/deltaR.h"
#include "DataFormats/Math/interface/deltaPhi.h"
#include "DataFormats/Math/interface/LorentzVector.h"
#include "RecoVertex/VertexPrimitives/interface/ConvertToFromReco.h"
#include "TVector3.h"
#include "DataFormats/PatCandidates/interface/Jet.h"

#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoTrackPairInfoBuilder.h"

namespace {
  // packed covariances can carry (rare) negative diagonals; a signed sqrt keeps
  // the pathology visible without writing NaN to the tree. NaN diagonals (seen
  // on some lostTracks pseudoTracks) are zeroed for the same reason.
  inline float signedSqrt(float v) {
    if (std::isnan(v))
      return 0;
    return v >= 0 ? std::sqrt(v) : -std::sqrt(-v);
  }
  inline float nanGuard(float v) { return std::isnan(v) ? 0 : v; }
}  // namespace

namespace btagbtvdeep {
  namespace v3proto {

    TrackPairInfoBuilder::TrackPairInfoBuilder()
        :

          valid_(false),
          track_i_pt_(0),
          track_t_pt_(0),

          pca_distpv_(0),
          pca_distance_(0),
          pca_significance_(0),
          pca_error_(0),

          pcaSeed_x_(0),
          pcaSeed_y_(0),
          pcaSeed_z_(0),
          pcaSeed_xerr_(0),
          pcaSeed_yerr_(0),
          pcaSeed_zerr_(0),
          pcaTrack_x_(0),
          pcaTrack_y_(0),
          pcaTrack_z_(0),
          pcaTrack_xerr_(0),
          pcaTrack_yerr_(0),
          pcaTrack_zerr_(0),

          dotprodTrack_(0),
          dotprodSeed_(0),
          pcaSeed_dist_(0),
          pcaTrack_dist_(0),
          pcaSeed_distsig_(0),
          pcaTrack_distsig_(0),

          dotprodTrackSeed2D_(0),
          dotprodTrackSeed2DV_(0),
          dotprodTrackSeed3D_(0),
          dotprodTrackSeed3DV_(0),

          pca_jetAxis_dist_(0),
          pca_jetAxis_dotprod_(0),
          pca_jetAxis_dEta_(0),
          pca_jetAxis_dPhi_(0),

          pair_mass_(0),
          pair_chargeProd_(0),
          pair_deltaR_(0),
          pair_pt_(0)

    {}

    void TrackPairInfoBuilder::buildTrackPairInfo(const reco::TransientTrack it,
                                                  const reco::TransientTrack tt,
                                                  const reco::Vertex& pv,
                                                  const pat::Jet& jet) {
      valid_ = false;

      GlobalVector jetdirection(jet.px(), jet.py(), jet.pz());
      GlobalPoint pvp(pv.x(), pv.y(), pv.z());

      VertexDistance3D distanceComputer;
      TwoTrackMinimumDistance dist;

      auto const& iImpactState = it.impactPointState();
      auto const& tImpactState = tt.impactPointState();

      if (dist.calculate(tImpactState, iImpactState)) {
        GlobalPoint ttPoint = dist.points().first;
        GlobalError ttPointErr = tImpactState.cartesianError().position();
        GlobalPoint seedPosition = dist.points().second;
        GlobalError seedPositionErr = iImpactState.cartesianError().position();

        Measurement1D m =
            distanceComputer.distance(VertexState(seedPosition, seedPositionErr), VertexState(ttPoint, ttPointErr));

        GlobalPoint cp(dist.crossingPoint());

        GlobalVector pairMomentum((Basic3DVector<float>)(it.track().momentum() + tt.track().momentum()));
        GlobalVector pvToPCA(cp - pvp);

        float cptopv = (cp - pvp).mag();
        float pvToPCAseed = (seedPosition - pvp).mag();
        float pvToPCAtrack = (ttPoint - pvp).mag();
        float distance = dist.distance();

        GlobalVector trackDir2D(tImpactState.globalDirection().x(), tImpactState.globalDirection().y(), 0.);
        GlobalVector seedDir2D(iImpactState.globalDirection().x(), iImpactState.globalDirection().y(), 0.);
        GlobalVector trackPCADir2D(ttPoint.x() - pvp.x(), ttPoint.y() - pvp.y(), 0.);
        GlobalVector seedPCADir2D(seedPosition.x() - pvp.x(), seedPosition.y() - pvp.y(), 0.);

        float dotprodTrack = (ttPoint - pvp).unit().dot(tImpactState.globalDirection().unit());
        float dotprodSeed = (seedPosition - pvp).unit().dot(iImpactState.globalDirection().unit());

        Line::PositionType pos(pvp);
        Line::DirectionType dir(jetdirection);
        Line::DirectionType pairMomentumDir(pairMomentum);
        Line jetLine(pos, dir);
        Line PCAMomentumLine(cp, pairMomentumDir);

        track_t_pt_ = tt.track().pt();
        track_i_pt_ = it.track().pt();

        pca_distpv_ = cptopv;
        pca_distance_ = distance;
        // NaN track covariances (rare lostTracks) propagate into the distance error
        pca_significance_ = nanGuard(m.significance());
        pca_error_ = nanGuard(m.error());

        pcaSeed_x_ = seedPosition.x();
        pcaSeed_y_ = seedPosition.y();
        pcaSeed_z_ = seedPosition.z();
        // cartesianError() holds VARIANCES on the diagonal: store errors
        pcaSeed_xerr_ = signedSqrt(seedPositionErr.cxx());
        pcaSeed_yerr_ = signedSqrt(seedPositionErr.cyy());
        pcaSeed_zerr_ = signedSqrt(seedPositionErr.czz());
        pcaTrack_x_ = ttPoint.x();
        pcaTrack_y_ = ttPoint.y();
        pcaTrack_z_ = ttPoint.z();
        pcaTrack_xerr_ = signedSqrt(ttPointErr.cxx());
        pcaTrack_yerr_ = signedSqrt(ttPointErr.cyy());
        pcaTrack_zerr_ = signedSqrt(ttPointErr.czz());

        dotprodTrack_ = dotprodTrack;
        dotprodSeed_ = dotprodSeed;
        pcaSeed_dist_ = pvToPCAseed;
        pcaTrack_dist_ = pvToPCAtrack;

        // per-leg PCA-point compatibility with the PV
        GlobalError pvErr = RecoVertex::convertError(pv.error());
        pcaSeed_distsig_ =
            distanceComputer.distance(VertexState(seedPosition, seedPositionErr), VertexState(pvp, pvErr))
                .significance();
        pcaTrack_distsig_ =
            distanceComputer.distance(VertexState(ttPoint, ttPointErr), VertexState(pvp, pvErr)).significance();

        dotprodTrackSeed2D_ = trackDir2D.unit().dot(seedDir2D.unit());
        dotprodTrackSeed3D_ = iImpactState.globalDirection().unit().dot(tImpactState.globalDirection().unit());
        dotprodTrackSeed2DV_ = trackPCADir2D.unit().dot(seedPCADir2D.unit());
        dotprodTrackSeed3DV_ = (seedPosition - pvp).unit().dot((ttPoint - pvp).unit());

        pca_jetAxis_dist_ = jetLine.distance(cp).mag();
        pca_jetAxis_dotprod_ = pairMomentum.unit().dot(jetdirection.unit());
        pca_jetAxis_dEta_ = std::fabs(pvToPCA.eta() - jetdirection.eta());
        pca_jetAxis_dPhi_ = std::fabs(reco::deltaPhi(pvToPCA.barePhi(), jetdirection.barePhi()));

        // pair kinematics (pi-mass hypothesis for the invariant mass)
        const double mpi = 0.13957039;
        math::PtEtaPhiMLorentzVector p4i(it.track().pt(), it.track().eta(), it.track().phi(), mpi);
        math::PtEtaPhiMLorentzVector p4t(tt.track().pt(), tt.track().eta(), tt.track().phi(), mpi);
        pair_mass_ = (p4i + p4t).M();
        pair_chargeProd_ = it.track().charge() * tt.track().charge();
        pair_deltaR_ = reco::deltaR(it.track().eta(), it.track().phi(), tt.track().eta(), tt.track().phi());
        pair_pt_ = pairMomentum.perp();

        valid_ = true;
      }
    }

  }  // namespace v3proto
}  // namespace btagbtvdeep
