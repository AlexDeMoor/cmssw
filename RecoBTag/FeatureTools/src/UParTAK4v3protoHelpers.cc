// Verbatim port of DeepNtuplizer helpers (gitlab cms-btv/DeepNTuples @ 12636f3); see the header.

#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoHelpers.h"

#include "DataFormats/Math/interface/deltaR.h"
#include "RecoVertex/VertexPrimitives/interface/ConvertToFromReco.h"
#include "RecoVertex/VertexPrimitives/interface/VertexState.h"
#include "RecoVertex/VertexTools/interface/VertexDistance3D.h"
#include "RecoVertex/VertexTools/interface/VertexDistanceXY.h"
#include "TrackingTools/GeomPropagators/interface/AnalyticalImpactPointExtrapolator.h"
#include "TrackingTools/TrajectoryState/interface/TrajectoryStateOnSurface.h"

namespace btagbtvdeep {
  namespace v3proto {

    namespace sorting {
      // DN src/sorting_modules.cpp:13-28
      std::vector<size_t> invertSortingVector(const std::vector<sortingClass<size_t> >& in) {
        size_t max = 0;
        for (const auto& s : in) {
          if (s.get() > max)
            max = s.get();
        }

        std::vector<size_t> out(max + 1, 0);
        for (size_t i = 0; i < in.size(); i++) {
          out.at(in.at(i).get()) = i;
        }
        return out;
      }
    }  // namespace sorting

    // DN src/helpers.cc:217-222
    Measurement1D vertexDxy(const reco::VertexCompositePtrCandidate& svcand, const reco::Vertex& pv) {
      VertexDistanceXY dist;
      reco::Vertex::CovarianceMatrix csv;
      svcand.fillVertexCovariance(csv);
      reco::Vertex svtx(svcand.vertex(), csv);
      return dist.distance(svtx, pv);
    }

    // DN src/helpers.cc:224-229
    Measurement1D vertexD3d(const reco::VertexCompositePtrCandidate& svcand, const reco::Vertex& pv) {
      VertexDistance3D dist;
      reco::Vertex::CovarianceMatrix csv;
      svcand.fillVertexCovariance(csv);
      reco::Vertex svtx(svcand.vertex(), csv);
      return dist.distance(svtx, pv);
    }

    // DN src/helpers.cc:231-235
    float vertexDdotP(const reco::VertexCompositePtrCandidate& sv, const reco::Vertex& pv) {
      reco::Candidate::Vector p = sv.momentum();
      reco::Candidate::Vector d(sv.vx() - pv.x(), sv.vy() - pv.y(), sv.vz() - pv.z());
      return p.Unit().Dot(d.Unit());
    }

    // DN src/ntuple_SV.cc:115-125 (== src/ntuple_V0.cc:119-129)
    bool compareDxyDxyErr(const reco::VertexCompositePtrCandidate& sva,
                          const reco::VertexCompositePtrCandidate& svb,
                          const reco::Vertex& pvref) {
      const reco::Vertex& pv = pvref;  // DN copies the PV (reco::Vertex pv=*spvp_); same values
      float adxy = vertexDxy(sva, pv).value();
      float bdxy = vertexDxy(svb, pv).value();
      float aerr = vertexDxy(sva, pv).error();
      float berr = vertexDxy(svb, pv).error();

      float asig = catchInfs(adxy / aerr, 0.);
      float bsig = catchInfs(bdxy / berr, 0.);
      return bsig < asig;
    }

    // DN src/ntuple_pfCands.cc:278-303
    float pdgIDCategory(const pat::PackedCandidate* PackedCandidate_) {
      if (abs(PackedCandidate_->pdgId()) == 11 and PackedCandidate_->charge() != 0) {
        return 0.0;
      } else if (abs(PackedCandidate_->pdgId()) == 13 and PackedCandidate_->charge() != 0) {
        return 1.0;
      } else if (abs(PackedCandidate_->pdgId()) == 22 and PackedCandidate_->charge() == 0) {
        return 2.0;
      } else if (abs(PackedCandidate_->pdgId()) != 22 and PackedCandidate_->charge() == 0 and
                 abs(PackedCandidate_->pdgId()) != 1 and abs(PackedCandidate_->pdgId()) != 2) {
        return 3.0;
      } else if (abs(PackedCandidate_->pdgId()) != 11 and abs(PackedCandidate_->pdgId()) != 13 and
                 PackedCandidate_->charge() != 0) {
        return 4.0;
      } else if (PackedCandidate_->charge() == 0 and abs(PackedCandidate_->pdgId()) == 1) {
        return 5.0;
      } else if (PackedCandidate_->charge() == 0 and abs(PackedCandidate_->pdgId()) == 2) {
        return 6.0;
      } else {
        return 7.0;
      }
    }

    // DN src/ntuple_pfCands.cc:681-692
    float mindrsvpfcand(const pat::PackedCandidate* pfcand,
                        const std::vector<reco::VertexCompositePtrCandidate>& secVertices,
                        float jetradius_) {
      float mindr_ = jetradius_;
      for (unsigned int i = 0; i < secVertices.size(); ++i) {
        if (!pfcand)
          continue;
        float tempdr_ = reco::deltaR(secVertices.at(i), *pfcand);
        if (tempdr_ < mindr_) {
          mindr_ = tempdr_;
        }
      }
      return mindr_;
    }

    // DN src/ntuple_pfCands.cc:694-733
    float mindistsvpfcand(const reco::TransientTrack track,
                          const std::vector<reco::VertexCompositePtrCandidate>& secVertices) {
      float mindist_ = 999.999;
      float out_dist = 0.0;
      for (unsigned int i = 0; i < secVertices.size(); ++i) {
        if (!track.isValid()) {
          continue;
        }
        reco::Vertex::CovarianceMatrix csv;
        secVertices.at(i).fillVertexCovariance(csv);
        reco::Vertex vertex(secVertices.at(i).vertex(), csv);
        if (!vertex.isValid()) {
          continue;
        }

        GlobalVector direction(secVertices.at(i).px(), secVertices.at(i).py(), secVertices.at(i).pz());

        AnalyticalImpactPointExtrapolator extrapolator(track.field());
        TrajectoryStateOnSurface tsos =
            extrapolator.extrapolate(track.impactPointState(), RecoVertex::convertPos(vertex.position()));

        VertexDistance3D dist;

        if (!tsos.isValid()) {
          continue;
        }
        GlobalPoint refPoint = tsos.globalPosition();
        GlobalError refPointErr = tsos.cartesianError().position();
        GlobalPoint vertexPosition = RecoVertex::convertPos(vertex.position());
        GlobalError vertexPositionErr = RecoVertex::convertError(vertex.error());

        std::pair<bool, Measurement1D> result(
            true, dist.distance(VertexState(vertexPosition, vertexPositionErr), VertexState(refPoint, refPointErr)));
        if (!result.first) {
          continue;
        }

        GlobalPoint impactPoint = tsos.globalPosition();
        GlobalVector IPVec(impactPoint.x() - vertex.x(), impactPoint.y() - vertex.y(), impactPoint.z() - vertex.z());
        double prod = IPVec.dot(direction);
        double sign = (prod >= 0) ? 1. : -1.;

        if (result.second.value() < mindist_) {
          float inv_dist = 1.0 / (sign * result.second.value() + 0.001);
          out_dist = inv_dist;
          mindist_ = result.second.value();
        }
      }
      return out_dist;
    }

  }  // namespace v3proto
}  // namespace btagbtvdeep
