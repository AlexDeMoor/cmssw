// Verbatim port of DeepNtuplizer interface/TrackPairInfoBuilder.h (gitlab cms-btv/DeepNTuples @ 12636f3);
// only the include guard and the namespace (deepntuples -> btagbtvdeep::v3proto) were changed.
// Differs from btagbtvdeep::TrackPairInfoBuilder (dPhi wrapping, NaN guards, sqrt errors): do not interchange.
#ifndef RecoBTag_FeatureTools_UParTAK4v3protoTrackPairInfoBuilder_h
#define RecoBTag_FeatureTools_UParTAK4v3protoTrackPairInfoBuilder_h

#include "DataFormats/GeometrySurface/interface/Line.h"
#include "TrackingTools/Records/interface/TransientTrackRecord.h"
#include "TrackingTools/IPTools/interface/IPTools.h"
#include "TrackingTools/PatternTools/interface/TwoTrackMinimumDistance.h"
#include "DataFormats/PatCandidates/interface/Jet.h"

namespace btagbtvdeep {
  namespace v3proto {

    class TrackPairInfoBuilder {
    public:
      TrackPairInfoBuilder();

      void buildTrackPairInfo(const reco::TransientTrack it,
                              const reco::TransientTrack tt,
                              const reco::Vertex& pv,
                              const pat::Jet& jet);

      // true only when TwoTrackMinimumDistance::calculate() succeeded; all other
      // getters return 0 otherwise (indistinguishable from real zeros without this)
      const bool valid() const { return valid_; }

      const float track_i_pt() const { return track_i_pt_; }
      const float track_t_pt() const { return track_t_pt_; }
      const float pca_distpv() const { return pca_distpv_; }
      const float pca_distance() const { return pca_distance_; }
      const float pca_significance() const { return pca_significance_; }
      const float pca_error() const { return pca_error_; }
      const float pcaSeed_x() const { return pcaSeed_x_; }
      const float pcaSeed_y() const { return pcaSeed_y_; }
      const float pcaSeed_z() const { return pcaSeed_z_; }
      const float pcaSeed_xerr() const { return pcaSeed_xerr_; }
      const float pcaSeed_yerr() const { return pcaSeed_yerr_; }
      const float pcaSeed_zerr() const { return pcaSeed_zerr_; }
      const float pcaTrack_x() const { return pcaTrack_x_; }
      const float pcaTrack_y() const { return pcaTrack_y_; }
      const float pcaTrack_z() const { return pcaTrack_z_; }
      const float pcaTrack_xerr() const { return pcaTrack_xerr_; }
      const float pcaTrack_yerr() const { return pcaTrack_yerr_; }
      const float pcaTrack_zerr() const { return pcaTrack_zerr_; }
      const float dotprodTrack() const { return dotprodTrack_; }
      const float dotprodSeed() const { return dotprodSeed_; }
      const float pcaSeed_dist() const { return pcaSeed_dist_; }
      const float pcaTrack_dist() const { return pcaTrack_dist_; }
      const float pcaSeed_distsig() const { return pcaSeed_distsig_; }
      const float pcaTrack_distsig() const { return pcaTrack_distsig_; }
      const float dotprodTrackSeed2D() const { return dotprodTrackSeed2D_; }
      const float dotprodTrackSeed2DV() const { return dotprodTrackSeed2DV_; }
      const float dotprodTrackSeed3D() const { return dotprodTrackSeed3D_; }
      const float dotprodTrackSeed3DV() const { return dotprodTrackSeed3DV_; }
      const float pca_jetAxis_dist() const { return pca_jetAxis_dist_; }
      const float pca_jetAxis_dotprod() const { return pca_jetAxis_dotprod_; }
      const float pca_jetAxis_dEta() const { return pca_jetAxis_dEta_; }
      const float pca_jetAxis_dPhi() const { return pca_jetAxis_dPhi_; }
      const float pair_mass() const { return pair_mass_; }
      const float pair_chargeProd() const { return pair_chargeProd_; }
      const float pair_deltaR() const { return pair_deltaR_; }
      const float pair_pt() const { return pair_pt_; }

    private:
      bool valid_;
      float track_i_pt_;
      float track_t_pt_;
      float pca_distpv_;
      float pca_distance_;
      float pca_significance_;
      float pca_error_;
      float pcaSeed_x_;
      float pcaSeed_y_;
      float pcaSeed_z_;
      float pcaSeed_xerr_;
      float pcaSeed_yerr_;
      float pcaSeed_zerr_;
      float pcaTrack_x_;
      float pcaTrack_y_;
      float pcaTrack_z_;
      float pcaTrack_xerr_;
      float pcaTrack_yerr_;
      float pcaTrack_zerr_;
      float dotprodTrack_;
      float dotprodSeed_;
      float pcaSeed_dist_;
      float pcaTrack_dist_;
      float pcaSeed_distsig_;
      float pcaTrack_distsig_;
      float dotprodTrackSeed2D_;
      float dotprodTrackSeed2DV_;
      float dotprodTrackSeed3D_;
      float dotprodTrackSeed3DV_;
      float pca_jetAxis_dist_;
      float pca_jetAxis_dotprod_;
      float pca_jetAxis_dEta_;
      float pca_jetAxis_dPhi_;
      float pair_mass_;
      float pair_chargeProd_;
      float pair_deltaR_;
      float pair_pt_;
    };

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif  // RecoBTag_FeatureTools_UParTAK4v3protoTrackPairInfoBuilder_h
