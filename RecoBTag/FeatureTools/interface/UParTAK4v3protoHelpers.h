#ifndef RecoBTag_FeatureTools_UParTAK4v3protoHelpers_h
#define RecoBTag_FeatureTools_UParTAK4v3protoHelpers_h

// Verbatim port of the DeepNtuplizer helpers that define the UParT v3 prototype inputs.
// Reference: gitlab cms-btv/DeepNTuples, commit 12636f3 (production of the 1B training ntuples).
// "DN <file>:<line>" comments cite DeepNtuplizer/{src,interface}/<file> at that commit.
// Do not "fix" or modernise anything here without re-running the input closure (V2): the
// training saw exactly these definitions, including their float/double mix.

#include <cmath>
#include <cstdint>
#include <vector>

#include "DataFormats/Candidate/interface/VertexCompositePtrCandidate.h"
#include "DataFormats/GeometryCommonDetAlgo/interface/Measurement1D.h"
#include "DataFormats/PatCandidates/interface/PackedCandidate.h"
#include "DataFormats/VertexReco/interface/Vertex.h"
#include "TrackingTools/TransientTrack/interface/TransientTrack.h"

namespace btagbtvdeep {
  namespace v3proto {

    // DN interface/ntuple_content.h:92-101
    inline const float& catchInfs(const float& in, const float& replace_value) {
      if (in == in) {
        if (std::isinf(in))
          return replace_value;
        else if (in < -1e32 || in > 1e32)
          return replace_value;
        return in;
      }
      return replace_value;
    }

    // DN interface/ntuple_content.h:103-111, with ntuple_content::useoffsets == true (DN ntuple_content.cc:13,
    // production cfi useOffsets=True)
    inline float catchInfsAndBound(const float& in,
                                   const float& replace_value,
                                   const float& lowerbound,
                                   const float& upperbound,
                                   const float offset = 0) {
      float withoutinfs = catchInfs(in, replace_value);
      if (withoutinfs + offset < lowerbound)
        return lowerbound;
      if (withoutinfs + offset > upperbound)
        return upperbound;
      withoutinfs += offset;  // useoffsets == true
      return withoutinfs;
    }

    namespace sorting {

      // DN interface/sorting_modules.h:31-115 (class sortingClass, verbatim)
      template <class T>
      class sortingClass {
      public:
        sortingClass() : sortValA(0), sortValB(0), sortValC(0), t_(0) {}

        sortingClass(const T& t, float sortA, float sortB = 0, float sortC = 0) {
          t_ = t;
          sortValA = sortA;
          sortValB = sortB;
          sortValC = sortC;
        }
        sortingClass(const sortingClass& rhs)
            : sortValA(rhs.sortValA), sortValB(rhs.sortValB), sortValC(rhs.sortValC), t_(rhs.t_) {}

        sortingClass& operator=(const sortingClass& rhs) {
          sortValA = (rhs.sortValA);
          sortValB = (rhs.sortValB);
          sortValC = (rhs.sortValC);
          t_ = (rhs.t_);
          return *this;
        }

        const T& get() const { return t_; }

        enum compareResult { cmp_smaller, cmp_greater, cmp_invalid };

        static inline bool isPhysValue(const float& val) {
          if (val != val)
            return false;
          if (std::isinf(val))
            return false;
          return true;
        }

        static inline compareResult compare(const sortingClass& a, const sortingClass& b, int validx = 0) {
          float vala = a.sortValA;
          float valb = b.sortValA;
          if (validx == 1) {
            vala = a.sortValB;
            valb = b.sortValB;
          } else if (validx == 2) {
            vala = a.sortValC;
            valb = b.sortValC;
          }
          if (isPhysValue(vala) && isPhysValue(valb) && valb != vala) {
            if (vala > valb)
              return cmp_greater;
            else
              return cmp_smaller;
          }
          if (isPhysValue(vala) && !isPhysValue(valb))
            return cmp_greater;
          if (!isPhysValue(vala) && isPhysValue(valb))
            return cmp_smaller;
          return cmp_invalid;
        }

        //hierarchical sort
        static bool compareByABC(const sortingClass& a, const sortingClass& b) {
          compareResult tmpres = compare(a, b, 0);
          if (tmpres == cmp_smaller)
            return true;
          if (tmpres == cmp_greater)
            return false;

          tmpres = compare(a, b, 1);
          if (tmpres == cmp_smaller)
            return true;
          if (tmpres == cmp_greater)
            return false;

          tmpres = compare(a, b, 2);
          if (tmpres == cmp_smaller)
            return true;
          if (tmpres == cmp_greater)
            return false;

          return false;
        }

        static bool compareByABCInv(const sortingClass& a, const sortingClass& b) { return compareByABC(b, a); }

        float sortValA, sortValB, sortValC;

        T t_;
      };

      // DN src/sorting_modules.cpp:13-28
      std::vector<size_t> invertSortingVector(const std::vector<sortingClass<size_t> >& in);

    }  // namespace sorting

    // DN src/helpers.cc:217-235
    Measurement1D vertexDxy(const reco::VertexCompositePtrCandidate& svcand, const reco::Vertex& pv);
    Measurement1D vertexD3d(const reco::VertexCompositePtrCandidate& svcand, const reco::Vertex& pv);
    float vertexDdotP(const reco::VertexCompositePtrCandidate& sv, const reco::Vertex& pv);

    // DN src/ntuple_SV.cc:115-125 and src/ntuple_V0.cc:119-129 (identical bodies). DN uses a static
    // ntuple_*::spvp_ PV pointer; here the PV is passed explicitly (same arithmetic).
    bool compareDxyDxyErr(const reco::VertexCompositePtrCandidate& sva,
                          const reco::VertexCompositePtrCandidate& svb,
                          const reco::Vertex& pvref);

    // DN src/ntuple_pfCands.cc:278-303 (anonymous-namespace pdgIDCategory)
    float pdgIDCategory(const pat::PackedCandidate* PackedCandidate_);

    // DN src/ntuple_pfCands.cc:681-692 (ntuple_pfCands::mindrsvpfcand, jetradius_ passed explicitly)
    float mindrsvpfcand(const pat::PackedCandidate* pfcand,
                        const std::vector<reco::VertexCompositePtrCandidate>& secVertices,
                        float jetradius_);

    // DN src/ntuple_pfCands.cc:694-733 (ntuple_pfCands::mindistsvpfcand)
    float mindistsvpfcand(const reco::TransientTrack track,
                          const std::vector<reco::VertexCompositePtrCandidate>& secVertices);

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif
