// Port of the DeepNtuplizer fill code for the UParT v3 prototype inputs (gitlab cms-btv/DeepNTuples @ 12636f3).
// Every stored value cites the DeepNtuplizer line ("DN <file>:<line>") whose right-hand side it reproduces
// verbatim. Only model inputs (io_spec.json) are computed; ntuple-only branches are skipped.

#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoFeatureBuilder.h"

#include <algorithm>
#include <cmath>

#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h"
#include "DataFormats/Math/interface/deltaPhi.h"
#include "DataFormats/Math/interface/deltaR.h"
#include "DataFormats/PatCandidates/interface/PackedCandidate.h"
#include "DataFormats/TrackReco/interface/HitPattern.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoChargedCandidateCollector.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoHelpers.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoTrackInfoBuilder.h"
#include "RecoBTag/FeatureTools/interface/UParTAK4v3protoTrackPairInfoBuilder.h"

namespace btagbtvdeep {
  namespace v3proto {

    namespace {
      typedef std::pair<edm::ProductID, unsigned int> DauKey;
      typedef std::pair<DauKey, DauKey> DauPairKey;

      // DN src/ntuple_V0.cc:38-43
      DauPairKey makeDauPairKey(const reco::VertexCompositePtrCandidate& v0) {
        const auto& daus = v0.daughterPtrVector();
        DauKey a = !daus.empty() ? DauKey(daus[0].id(), daus[0].key()) : DauKey();  // DN: daus.size() > 0
        DauKey b = daus.size() > 1 ? DauKey(daus[1].id(), daus[1].key()) : DauKey();
        return a < b ? DauPairKey(a, b) : DauPairKey(b, a);
      }

      // DN src/ntuple_V0.cc:45-50
      int v0HypothesisId(const reco::VertexCompositePtrCandidate& v0) { return v0.mass() < 0.8 ? 310 : 3122; }
    }  // namespace

    void FeatureBuilder::setEvent(const reco::Vertex& pv,
                                  const std::vector<reco::VertexCompositePtrCandidate>& svs,
                                  const std::vector<reco::VertexCompositePtrCandidate>& v0s,
                                  const edm::View<reco::Candidate>* lostTracks,
                                  const std::vector<pat::Tau>& taus,
                                  const edm::ESHandle<TransientTrackBuilder>& builder) {
      pv_ = &pv;
      svs_ = &svs;
      lostTracks_ = cfg_.includeLostTracks ? lostTracks : nullptr;
      builder_ = builder;

      // tau signal candidates, DN src/ntuple_pfCands.cc:319-335 (per jet in DN, event-level content)
      float min_pt_for_taus_ = 5.0;
      float max_eta_for_taus_ = 2.5;
      tau_pfcandidates_.clear();
      for (size_t itau = 0; itau < taus.size(); itau++) {
        if (taus.at(itau).pt() < min_pt_for_taus_)
          continue;
        if (fabs(taus.at(itau).eta()) > max_eta_for_taus_)
          continue;
        for (unsigned ipart = 0; ipart < taus.at(itau).signalCands().size(); ipart++) {
          const pat::PackedCandidate* pfcand =
              dynamic_cast<const pat::PackedCandidate*>(taus.at(itau).signalCands()[ipart].get());
          if (!pfcand)  // DN dereferences unconditionally; MiniAOD signal candidates are PackedCandidates
            continue;
          tau_pfcandidates_.push_back(pfcand->p4());
        }
      }

      // SV daughters keyed by (ProductID, key), first SV wins; DN src/ntuple_pfCands.cc:337-344
      svDaughterMap_.clear();
      for (size_t isv = 0; isv < svs.size(); isv++) {
        for (const reco::CandidatePtr& dau : svs.at(isv).daughterPtrVector()) {
          svDaughterMap_.emplace(std::make_pair(dau.id(), (unsigned int)dau.key()), isv);
        }
      }

      // full-collection sorts, DN src/ntuple_SV.cc:137-139 and src/ntuple_V0.cc:140-142
      svsSorted_ = svs;
      std::sort(svsSorted_.begin(), svsSorted_.end(), [&pv](const auto& a, const auto& b) {
        return compareDxyDxyErr(a, b, pv);
      });
      v0sSorted_ = v0s;
      std::sort(v0sSorted_.begin(), v0sSorted_.end(), [&pv](const auto& a, const auto& b) {
        return compareDxyDxyErr(a, b, pv);
      });

      // DN src/ntuple_V0.cc:144-148
      pairHypotheses_.clear();
      for (const reco::VertexCompositePtrCandidate& v0 : v0sSorted_)
        pairHypotheses_[makeDauPairKey(v0)].insert(v0HypothesisId(v0));
    }

    unsigned int FeatureBuilder::sanitize(std::vector<float>& v) {
      // non-finite values that survive the DeepNtuplizer guards -> 0 (as UParT v2's catch_infs default)
      unsigned int n = 0;
      for (auto& x : v) {
        if (!std::isfinite(x)) {
          x = 0.f;
          ++n;
        }
      }
      return n;
    }

    void FeatureBuilder::build(const pat::Jet& jet, btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) {
      if (pv_ == nullptr)
        throw cms::Exception("LogicError") << "v3proto::FeatureBuilder::build called before setEvent";
      fillJet(jet, f);
      fillCharged(jet, f);
      fillNeutral(jet, f);
      fillSV(jet, f);
      fillV0(jet, f);
      f.n_nonfinite = sanitize(f.jet_features) + sanitize(f.cpf_features) + sanitize(f.npf_features) +
                      sanitize(f.vtx_features) + sanitize(f.lt_features) + sanitize(f.pair_features);
    }

    // ---------------------------------------------------------------- jet: DN src/ntuple_JetInfo.cc:588-592
    void FeatureBuilder::fillJet(const pat::Jet& jet,
                                 btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const {
      f.jet_features.assign(jet::kNFeatures, 0.f);
      float jet_pt_ = jet.correctedJet("Uncorrected").pt();          // DN ntuple_JetInfo.cc:588
      float jet_eta_ = jet.correctedJet("Uncorrected").eta();        // DN ntuple_JetInfo.cc:589
      float jet_phi_ = jet.correctedJet("Uncorrected").phi();        // DN ntuple_JetInfo.cc:590
      float jet_energy_ = jet.correctedJet("Uncorrected").energy();  // DN ntuple_JetInfo.cc:592
      f.jet_features[jet::jet_pt] = jet_pt_;
      f.jet_features[jet::jet_eta] = jet_eta_;
      f.jet_features[jet::jet_phi] = jet_phi_;
      f.jet_features[jet::jet_energy] = jet_energy_;
    }

    // ------------------------------------------------- cpf + pair: DN src/ntuple_pfCands.cc, src/ntuple_pairwise.cc
    void FeatureBuilder::fillCharged(const pat::Jet& jet,
                                     btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) {
      // DN ntuple_pfCands.cc:310-317
      math::XYZVector jetDir = jet.momentum().Unit();
      GlobalVector jetRefTrackDir(jet.px(), jet.py(), jet.pz());
      const reco::Vertex& pv = *pv_;
      const float jet_uncorr_pt = jet.correctedJet("Uncorrected").pt();
      const float jet_uncorr_e = jet.correctedJet("Uncorrected").energy();
      const std::vector<reco::VertexCompositePtrCandidate>& secVertices = *svs_;

      TrackInfoBuilder trackinfo(builder_);  // DN ntuple_pfCands.cc:346

      // unified charged list, DN ntuple_pfCands.cc:351-356 (== ntuple_pairwise.cc:138-143)
      ChargedCandidateCuts ccuts{cfg_.minCandidatePt,
                                 cfg_.maxLTDeltaR,
                                 cfg_.maxLTPtErrRel,
                                 cfg_.jetradius,
                                 cfg_.maxChargedDxy,
                                 cfg_.maxChargedDz};
      const std::vector<ChargedCandidate> chargedList =
          collectChargedCandidates(jet, lostTracks_, pv, secVertices, builder_, ccuts);

      f.n_cpf_total = chargedList.size();
      const size_t n_Cpfcand_ = std::min(chargedList.size(), (size_t)cfg_.maxCpf);
      f.n_cpf = n_Cpfcand_;
      f.cpf_features.assign(n_Cpfcand_ * cpf::kNFeatures, 0.f);

      // charged fill, DN ntuple_pfCands.cc:392-569
      for (size_t fillntupleentry = 0; fillntupleentry < n_Cpfcand_; fillntupleentry++) {
        const pat::PackedCandidate* PackedCandidate_ = chargedList.at(fillntupleentry).cand;
        float* row = &f.cpf_features[fillntupleentry * cpf::kNFeatures];

        float drminpfcandsv_ = mindrsvpfcand(PackedCandidate_, secVertices, cfg_.jetradius);  // DN :396
        float pdgid_ = pdgIDCategory(PackedCandidate_);                                       // DN :398

        row[cpf::Cpfcan_pdgID] = pdgid_;                                                                     // DN :402
        row[cpf::Cpfcan_pt] = PackedCandidate_->pt();                                                        // DN :404
        row[cpf::Cpfcan_px] = PackedCandidate_->px();                                                        // DN :405
        row[cpf::Cpfcan_py] = PackedCandidate_->py();                                                        // DN :406
        row[cpf::Cpfcan_pz] = PackedCandidate_->pz();                                                        // DN :407
        row[cpf::Cpfcan_ptrel] = catchInfsAndBound(PackedCandidate_->pt() / jet_uncorr_pt, 0, -1, 0, -1);    // DN :410
        row[cpf::Cpfcan_erel] = catchInfsAndBound(PackedCandidate_->energy() / jet_uncorr_e, 0, -1, 0, -1);  // DN :411
        row[cpf::Cpfcan_e] = PackedCandidate_->energy();                                                     // DN :412
        row[cpf::Cpfcan_phirel] =
            catchInfsAndBound(fabs(reco::deltaPhi(PackedCandidate_->phi(), jet.phi())), 0, -2, 0, -0.5);  // DN :413
        row[cpf::Cpfcan_etarel] =
            catchInfsAndBound(fabs(PackedCandidate_->eta() - jet.eta()), 0, -2, 0, -0.5);                     // DN :414
        row[cpf::Cpfcan_deltaR] = catchInfsAndBound(reco::deltaR(*PackedCandidate_, jet), 0, -0.6, 0, -0.6);  // DN :415
        row[cpf::Cpfcan_dxy] = catchInfsAndBound(PackedCandidate_->dxy(), 0, -50, 50);                        // DN :416

        const uint16_t firsthit = PackedCandidate_->firstHit();  // DN :419-429
        if (firsthit != 0) {
          row[cpf::Cpfcan_firsthit_subdet] = reco::HitPattern::getSubStructure(firsthit);
          row[cpf::Cpfcan_firsthit_layer] = reco::HitPattern::getLayer(firsthit);
          row[cpf::Cpfcan_firsthit_valid] = reco::HitPattern::validHitFilter(firsthit);
        } else {  // firstHit word not stored (pt<=0.95, not SV/V0-whitelisted)
          row[cpf::Cpfcan_firsthit_subdet] = -1;
          row[cpf::Cpfcan_firsthit_layer] = -1;
          row[cpf::Cpfcan_firsthit_valid] = 0;
        }

        row[cpf::Cpfcan_dxyerrinv] = PackedCandidate_->hasTrackDetails()
                                         ? catchInfsAndBound(1 / PackedCandidate_->dxyError(), 0, -1, 10000.)
                                         : -1;  // DN :431
        row[cpf::Cpfcan_dxysig] =
            PackedCandidate_->hasTrackDetails()
                ? catchInfsAndBound(fabs(PackedCandidate_->dxy() / PackedCandidate_->dxyError()), 0., -2000, 2000)
                : 0.;  // DN :432

        row[cpf::Cpfcan_dz] = PackedCandidate_->dz();  // DN :434
        row[cpf::Cpfcan_dzerrinv] = PackedCandidate_->hasTrackDetails()
                                        ? catchInfsAndBound(1 / PackedCandidate_->dzError(), 0, -1, 10000.)
                                        : -1;  // DN :435
        row[cpf::Cpfcan_dzsig] =
            PackedCandidate_->hasTrackDetails()
                ? catchInfsAndBound(PackedCandidate_->dz() / PackedCandidate_->dzError(), 0., -2000, 2000)
                : 0.;                                                                        // DN :436
        row[cpf::Cpfcan_dzAssociatedPV] = catchInfs(PackedCandidate_->dzAssociatedPV(), 0);  // DN :437
        row[cpf::Cpfcan_VTX_ass] = PackedCandidate_->pvAssociationQuality();                 // DN :438

        row[cpf::Cpfcan_fromPV] = PackedCandidate_->fromPV();                                         // DN :440
        row[cpf::Cpfcan_qp] = (PackedCandidate_->charge() * PackedCandidate_->pt()) / jet_uncorr_pt;  // DN :441
        row[cpf::Cpfcan_qdotp] = PackedCandidate_->charge() * PackedCandidate_->pt();                 // DN :442
        row[cpf::Cpfcan_qoverp] = PackedCandidate_->charge() / PackedCandidate_->pt();                // DN :443

        row[cpf::Cpfcan_CaloFrac] = PackedCandidate_->caloFraction();  // DN :451
        row[cpf::Cpfcan_HadFrac] = PackedCandidate_->hcalFraction();   // DN :452
        row[cpf::Cpfcan_ECaloDiff] = (PackedCandidate_->caloFraction() - 2 * PackedCandidate_->hcalFraction()) *
                                     PackedCandidate_->energy();  // DN :453

        row[cpf::Cpfcan_puppiw] = PackedCandidate_->puppiWeight();            // DN :463 (stored MiniAOD weight)
        row[cpf::Cpfcan_puppiwNoLep] = PackedCandidate_->puppiWeightNoLep();  // DN :464

        trackinfo.buildTrackInfo(PackedCandidate_, jetDir, jetRefTrackDir, pv);  // DN :466

        const reco::TransientTrack ttrack = trackinfo.getTTrack();  // DN :468-473
        float mindistsv = mindistsvpfcand(ttrack, secVertices);
        float eng_mindistsv = std::log(std::fabs(mindistsv) + 1.0);

        row[cpf::Cpfcan_distminsv] = mindistsv;
        row[cpf::Cpfcan_distminsv2] = eng_mindistsv;

        row[cpf::Cpfcan_BtagPf_trackMomentum] = catchInfsAndBound(trackinfo.getTrackMomentum(), 0, 0, 1000);  // DN :476
        row[cpf::Cpfcan_BtagPf_trackEta] = catchInfsAndBound(trackinfo.getTrackEta(), 0, -5, 5);              // DN :477
        row[cpf::Cpfcan_BtagPf_trackEtaRel] = catchInfsAndBound(trackinfo.getTrackEtaRel(), 0, -5, 15);       // DN :478
        row[cpf::Cpfcan_BtagPf_trackPtRel] = catchInfsAndBound(trackinfo.getTrackPtRel(), 0, -1, 4);          // DN :479
        row[cpf::Cpfcan_BtagPf_trackPPar] = catchInfsAndBound(trackinfo.getTrackPPar(), 0, -1e5, 1e5);        // DN :480
        row[cpf::Cpfcan_BtagPf_trackDeltaR] = catchInfsAndBound(trackinfo.getTrackDeltaR(), 0, -5, 5);        // DN :481
        row[cpf::Cpfcan_BtagPf_trackPtRatio] = catchInfsAndBound(trackinfo.getTrackPtRatio(), 0, -1, 10);     // DN :482
        row[cpf::Cpfcan_BtagPf_trackPParRatio] =
            catchInfsAndBound(trackinfo.getTrackPParRatio(), 0, -10, 100);                                    // DN :483
        row[cpf::Cpfcan_BtagPf_trackSip3dVal] = catchInfsAndBound(trackinfo.getTrackSip3dVal(), 0, -1, 1e5);  // DN :484
        row[cpf::Cpfcan_BtagPf_trackSip3dSig] = catchInfsAndBound(trackinfo.getTrackSip3dSig(), 0, -1, 4e4);  // DN :485
        row[cpf::Cpfcan_BtagPf_trackSip2dVal] = catchInfsAndBound(trackinfo.getTrackSip2dVal(), 0, -1, 70);   // DN :486
        row[cpf::Cpfcan_BtagPf_trackSip2dSig] = catchInfsAndBound(trackinfo.getTrackSip2dSig(), 0, -1, 4e4);  // DN :487
        row[cpf::Cpfcan_BtagPf_trackDecayLen] = trackinfo.getTrackJetDecayLen();                              // DN :488
        row[cpf::Cpfcan_BtagPf_trackJetDistVal] =
            catchInfsAndBound(trackinfo.getTrackJetDistVal(), 0, -20, 1);  // DN :489

        // tau specific prior to any puppi weight application, DN :503-507
        if (std::find(tau_pfcandidates_.begin(), tau_pfcandidates_.end(), PackedCandidate_->p4()) !=
            tau_pfcandidates_.end())
          row[cpf::Cpfcan_tau_signal] = 1.0;
        else
          row[cpf::Cpfcan_tau_signal] = 0.0;

        float cand_charge_ = PackedCandidate_->charge();  // DN :509-510
        row[cpf::Cpfcan_charge] = cand_charge_;
        row[cpf::Cpfcan_lostInnerHits] = catchInfs(PackedCandidate_->lostInnerHits(), 2);           // DN :511
        row[cpf::Cpfcan_numberOfPixelHits] = catchInfs(PackedCandidate_->numberOfPixelHits(), -1);  // DN :512
        row[cpf::Cpfcan_numberOfStripHits] =
            catchInfs(PackedCandidate_->numberOfHits() - PackedCandidate_->numberOfPixelHits(), -1);  // DN :513
        row[cpf::Cpfcan_numberOfStripLayers] =
            catchInfs(PackedCandidate_->stripLayersWithMeasurement(), -1);                // DN :514
        row[cpf::Cpfcan_numberOfHits] = catchInfs(PackedCandidate_->numberOfHits(), -1);  // DN :515
        row[cpf::Cpfcan_numberOfPixelLayers] =
            catchInfs(PackedCandidate_->pixelLayersWithMeasurement(), -1);  // DN :516
        row[cpf::Cpfcan_numberOfTrackerLayers] =
            catchInfs(PackedCandidate_->trackerLayersWithMeasurement(), -1);     // DN :517
        row[cpf::Cpfcan_trackHighPurity] = PackedCandidate_->trackHighPurity();  // DN :518
        row[cpf::Cpfcan_ptErr] = PackedCandidate_->hasTrackDetails()
                                     ? catchInfsAndBound(PackedCandidate_->pseudoTrack().ptError(), -1, -1, 1e5)
                                     : -1;                               // DN :519
        row[cpf::Cpfcan_trkAlgo] = PackedCandidate_->trkOriginalAlgo();  // DN :520

        row[cpf::Cpfcan_chi2] = PackedCandidate_->hasTrackDetails()
                                    ? catchInfsAndBound(PackedCandidate_->pseudoTrack().normalizedChi2(), 300, -1, 300)
                                    : -1;  // DN :522-523
        //for some reason this returns the quality enum not a mask.
        row[cpf::Cpfcan_quality] = PackedCandidate_->hasTrackDetails() ? PackedCandidate_->pseudoTrack().qualityMask()
                                                                       : (1 << reco::TrackBase::loose);  // DN :525-526
        row[cpf::Cpfcan_drminsv] = catchInfsAndBound(drminpfcandsv_, 0, -0.4, 0, -0.4);                  // DN :527

        const reco::CandidatePtr& candPtr = chargedList.at(fillntupleentry).ptr;  // DN :529-538
        const auto svDauIt = svDaughterMap_.find(std::make_pair(candPtr.id(), (unsigned int)candPtr.key()));
        if (svDauIt != svDaughterMap_.end()) {
          row[cpf::Cpfcan_matchedToSV] = 1;
        } else {
          row[cpf::Cpfcan_matchedToSV] = 0;
        }

        row[cpf::Cpfcan_isLostTrack] = chargedList.at(fillntupleentry).isLostTrack ? 1.0 : 0.0;  // DN :540
      }

      // ---------------- pairs, DN src/ntuple_pairwise.cc:143-245 (same unified list, built once here)
      const size_t n_Cpfcand2_ = std::min(chargedList.size(), (size_t)800);  // ntuple_pairwise.h:72 max_pfcand_
      int n_cpf_ = std::min((int)cfg_.maxPairSeeds, (int)n_Cpfcand2_);
      f.n_pair_seeds = n_cpf_;

      // one transient track per seed, built once before the O(n^2) pair loop; DN pairwise.cc:157-165
      std::vector<const pat::PackedCandidate*> seedCand(n_cpf_, nullptr);
      std::vector<reco::TransientTrack> seedTrack(n_cpf_);
      for (int i = 0; i < n_cpf_; i++) {
        const pat::PackedCandidate* cand = chargedList.at(i).cand;
        if (cand && cand->hasTrackDetails()) {
          seedCand[i] = cand;
          seedTrack[i] = builder_->build(cand->pseudoTrack());
        }
      }

      const size_t nPairs = n_cpf_ > 1 ? (size_t)n_cpf_ * (n_cpf_ - 1) / 2 : 0;
      f.n_pair = nPairs;
      f.pair_features.assign(nPairs * pair::kNFeatures, 0.f);
      size_t counter = 0;
      for (int i = 0; i < n_cpf_; i++) {
        for (int j = 0; j < i; j++) {
          TrackPairInfoBuilder trkpairinfo;

          bool legsvalid = seedCand[i] && seedCand[j];  // DN pairwise.cc:175-178
          if (legsvalid) {
            trkpairinfo.buildTrackPairInfo(seedTrack[i], seedTrack[j], pv, jet);
          }

          float* row = &f.pair_features[counter * pair::kNFeatures];
          row[pair::pair_pca_distpv] = trkpairinfo.pca_distpv();                    // DN pairwise.cc:180
          row[pair::pair_pca_distance] = trkpairinfo.pca_distance();                // DN :181
          row[pair::pair_pca_significance] = trkpairinfo.pca_significance();        // DN :182
          row[pair::pair_dotprod1] = trkpairinfo.dotprodTrack();                    // DN :203
          row[pair::pair_dotprod2] = trkpairinfo.dotprodSeed();                     // DN :204
          row[pair::pair_pca_dist1] = trkpairinfo.pcaSeed_dist();                   // DN :206
          row[pair::pair_pca_dist2] = trkpairinfo.pcaTrack_dist();                  // DN :207
          row[pair::pair_dotprod12_2D] = trkpairinfo.dotprodTrackSeed2D();          // DN :209
          row[pair::pair_dotprod12_2DV] = trkpairinfo.dotprodTrackSeed2DV();        // DN :210
          row[pair::pair_dotprod12_3D] = trkpairinfo.dotprodTrackSeed3D();          // DN :211
          row[pair::pair_dotprod12_3DV] = trkpairinfo.dotprodTrackSeed3DV();        // DN :212
          row[pair::pair_pca_jetAxis_dist] = trkpairinfo.pca_jetAxis_dist();        // DN :214
          row[pair::pair_pca_jetAxis_dotprod] = trkpairinfo.pca_jetAxis_dotprod();  // DN :215
          row[pair::pair_pca_jetAxis_dEta] = trkpairinfo.pca_jetAxis_dEta();        // DN :216
          row[pair::pair_pca_jetAxis_dPhi] = trkpairinfo.pca_jetAxis_dPhi();        // DN :217
          row[pair::pair_valid] = trkpairinfo.valid();                              // DN :219
          row[pair::pair_chargeProd] = trkpairinfo.pair_chargeProd();               // DN :234
          counter++;
        }
      }
    }

    // ---------------------------------------------------------------- npf: DN src/ntuple_pfCands.cc
    void FeatureBuilder::fillNeutral(const pat::Jet& jet,
                                     btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) {
      const float jet_uncorr_pt = jet.correctedJet("Uncorrected").pt();
      const float jet_uncorr_e = jet.correctedJet("Uncorrected").energy();
      const std::vector<reco::VertexCompositePtrCandidate>& secVertices = *svs_;

      // neutrals keep the daughter-index sorting scheme, DN ntuple_pfCands.cc:374-388
      std::vector<sorting::sortingClass<size_t> > sortedneutrals;
      for (unsigned int i = 0; i < jet.numberOfDaughters(); i++) {
        const pat::PackedCandidate* PackedCandidate = dynamic_cast<const pat::PackedCandidate*>(jet.daughter(i));
        if (PackedCandidate) {
          if (PackedCandidate->pt() < cfg_.minCandidatePt)
            continue;
          if (PackedCandidate->charge() == 0) {
            sortedneutrals.push_back(
                sorting::sortingClass<size_t>(i,
                                              -1,
                                              -mindrsvpfcand(PackedCandidate, secVertices, cfg_.jetradius),
                                              PackedCandidate->pt() / jet_uncorr_pt));
          }
        }
      }
      std::sort(sortedneutrals.begin(), sortedneutrals.end(), sorting::sortingClass<size_t>::compareByABCInv);
      std::vector<size_t> sortedneutralsindices;
      const size_t n_Npfcand_ = std::min(sortedneutrals.size(), (size_t)cfg_.maxNpf);
      sortedneutralsindices = sorting::invertSortingVector(sortedneutrals);
      f.n_npf_total = sortedneutrals.size();
      f.n_npf = n_Npfcand_;
      f.npf_features.assign(n_Npfcand_ * npf::kNFeatures, 0.f);

      // neutral fill, DN ntuple_pfCands.cc:571-631
      for (unsigned int i = 0; i < jet.numberOfDaughters(); i++) {
        const pat::PackedCandidate* PackedCandidate_ = dynamic_cast<const pat::PackedCandidate*>(jet.daughter(i));
        if (!PackedCandidate_)
          continue;
        if (PackedCandidate_->pt() < cfg_.minCandidatePt)
          continue;
        if (PackedCandidate_->charge() != 0)
          continue;

        float drminpfcandsv_ = mindrsvpfcand(PackedCandidate_, secVertices, cfg_.jetradius);  // DN :579

        size_t fillntupleentry = sortedneutralsindices.at(i);  // DN :585-586
        if (fillntupleentry >= n_Npfcand_)
          continue;
        float* row = &f.npf_features[fillntupleentry * npf::kNFeatures];

        row[npf::Npfcan_pt] = PackedCandidate_->pt();                                                        // DN :588
        row[npf::Npfcan_px] = PackedCandidate_->px();                                                        // DN :589
        row[npf::Npfcan_py] = PackedCandidate_->py();                                                        // DN :590
        row[npf::Npfcan_pz] = PackedCandidate_->pz();                                                        // DN :591
        row[npf::Npfcan_ptrel] = catchInfsAndBound(PackedCandidate_->pt() / jet_uncorr_pt, 0, -1, 0, -1);    // DN :594
        row[npf::Npfcan_erel] = catchInfsAndBound(PackedCandidate_->energy() / jet_uncorr_e, 0, -1, 0, -1);  // DN :595
        row[npf::Npfcan_e] = PackedCandidate_->energy();                                                     // DN :596
        row[npf::Npfcan_puppiw] = PackedCandidate_->puppiWeight();                                           // DN :597
        row[npf::Npfcan_puppiwNoLep] = PackedCandidate_->puppiWeightNoLep();                                 // DN :598
        row[npf::Npfcan_phirel] =
            catchInfsAndBound(fabs(reco::deltaPhi(PackedCandidate_->phi(), jet.phi())), 0, -2, 0, -0.5);  // DN :599
        row[npf::Npfcan_etarel] =
            catchInfsAndBound(fabs(PackedCandidate_->eta() - jet.eta()), 0, -2, 0, -0.5);                     // DN :600
        row[npf::Npfcan_deltaR] = catchInfsAndBound(reco::deltaR(*PackedCandidate_, jet), 0, -0.6, 0, -0.6);  // DN :601
        row[npf::Npfcan_isGamma] = 0;                                                                         // DN :602
        if (fabs(PackedCandidate_->pdgId()) == 22)
          row[npf::Npfcan_isGamma] = 1;                                // DN :603
        row[npf::Npfcan_CaloFrac] = PackedCandidate_->caloFraction();  // DN :604
        row[npf::Npfcan_HadFrac] = PackedCandidate_->hcalFraction();   // DN :605
        row[npf::Npfcan_ECaloDiff] = (PackedCandidate_->caloFraction() - 2 * PackedCandidate_->hcalFraction()) *
                                     PackedCandidate_->energy();  // DN :606

        row[npf::Npfcan_drminsv] = catchInfsAndBound(drminpfcandsv_, 0, -0.4, 0, -0.4);  // DN :610
        // tau specific prior to any puppi weight application, DN :611-615
        if (std::find(tau_pfcandidates_.begin(), tau_pfcandidates_.end(), PackedCandidate_->p4()) !=
            tau_pfcandidates_.end())
          row[npf::Npfcan_tau_signal] = 1.0;
        else
          row[npf::Npfcan_tau_signal] = 0.0;
      }
    }

    // ---------------------------------------------------------------- vtx: DN src/ntuple_SV.cc:127-286
    void FeatureBuilder::fillSV(const pat::Jet& jet,
                                btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const {
      const float jet_uncorr_e = jet.correctedJet("Uncorrected").energy();  // DN :130
      const float jet_uncorr_pt = jet.correctedJet("Uncorrected").pt();     // DN :131
      const reco::Vertex& pv = *pv_;                                        // DN :132

      double jet_radius = cfg_.jetR;  // DN :152 (jetR() >= 0 for AK4: the subjet branch is inactive)

      std::vector<float>& out = f.vtx_features;
      out.clear();
      unsigned int sv_num_ = 0;
      unsigned int n_total = 0;
      for (const reco::VertexCompositePtrCandidate& sv : svsSorted_) {
        if (reco::deltaR(sv, jet) > jet_radius) {  // DN :164
          continue;
        }
        ++n_total;
        if (cfg_.maxVtx > sv_num_) {  // DN :165 ((int)max_sv>sv_num_)
          out.resize((sv_num_ + 1) * vtx::kNFeatures, 0.f);
          float* row = &out[sv_num_ * vtx::kNFeatures];

          // stored-float intermediates, exactly as the ntuple module keeps them
          const float sv_chi2_ = sv.vertexChi2();              // DN :179
          const float sv_ndf_ = sv.vertexNdof();               // DN :180
          const float sv_dxy_ = vertexDxy(sv, pv).value();     // DN :182
          const float sv_costhetasvpv_ = vertexDdotP(sv, pv);  // DN :190

          row[vtx::sv_pt] = sv.pt();                                                            // DN :168
          row[vtx::sv_px] = sv.px();                                                            // DN :169
          row[vtx::sv_py] = sv.py();                                                            // DN :170
          row[vtx::sv_pz] = sv.pz();                                                            // DN :171
          row[vtx::sv_etarel] = catchInfsAndBound(fabs(sv.eta() - jet.eta()) - 0.5, 0, -2, 0);  // DN :174
          row[vtx::sv_phirel] =
              catchInfsAndBound(fabs(reco::deltaPhi(sv.phi(), jet.phi())) - 0.5, 0, -2, 0);          // DN :175
          row[vtx::sv_deltaR] = catchInfsAndBound(fabs(reco::deltaR(sv, jet)) - 0.5, 0, -2, 0);      // DN :176
          row[vtx::sv_mass] = sv.mass();                                                             // DN :177
          row[vtx::sv_ntracks] = sv.numberOfDaughters();                                             // DN :178
          row[vtx::sv_chi2] = sv_chi2_;                                                              // DN :179
          row[vtx::sv_normchi2] = catchInfsAndBound(sv_chi2_ / sv_ndf_, 1000, -1000, 1000);          // DN :181
          row[vtx::sv_dxy] = sv_dxy_;                                                                // DN :182
          row[vtx::sv_dxysig] = catchInfsAndBound(sv_dxy_ / vertexDxy(sv, pv).error(), 0, -1, 800);  // DN :185
          row[vtx::sv_d3d] = vertexD3d(sv, pv).value();                                              // DN :186
          row[vtx::sv_d3dsig] =
              catchInfsAndBound(vertexD3d(sv, pv).value() / vertexD3d(sv, pv).error(), 0, -1, 800);  // DN :189
          row[vtx::sv_costhetasvpv] = sv_costhetasvpv_;                                              // DN :190

          row[vtx::sv_enratio] = sv.energy() / jet_uncorr_e;  // DN :193
          row[vtx::sv_e] = sv.energy();                       // DN :194

          row[vtx::sv_ptrel] = catchInfs(sv.pt() / jet_uncorr_pt, 0);  // DN :262
          row[vtx::sv_dzToPV] = sv.vz() - pv.z();                      // DN :263
          const float costheta = sv_costhetasvpv_;                     // DN :264-267
          const float sintheta = std::sqrt(std::max(0.f, 1.f - costheta * costheta));
          const float svp = sv.p();
          row[vtx::sv_masscor] = catchInfsAndBound(
              std::sqrt(sv.mass() * sv.mass() + svp * svp * sintheta * sintheta) + svp * sintheta, 0, 0, 1000);

          sv_num_++;
        }
      }
      f.n_vtx = sv_num_;
      f.n_vtx_total = n_total;
    }

    // ---------------------------------------------------------------- lt = V0: DN src/ntuple_V0.cc:131-240
    void FeatureBuilder::fillV0(const pat::Jet& jet,
                                btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) const {
      const float jet_uncorr_e = jet.correctedJet("Uncorrected").energy();  // DN :133
      const float jet_uncorr_pt = jet.correctedJet("Uncorrected").pt();     // DN :134
      const reco::Vertex& pv = *pv_;                                        // DN :135

      double jet_radius = cfg_.jetR;  // DN :154

      // daughters of the IVF SVs inside this jet, keyed by (ProductID, key); DN :164-170
      std::set<DauKey> jetSvDaughters;
      for (const reco::VertexCompositePtrCandidate& sv : *svs_) {
        if (reco::deltaR(sv, jet) > jet_radius)
          continue;
        for (const reco::CandidatePtr& dau : sv.daughterPtrVector())
          jetSvDaughters.insert(DauKey(dau.id(), dau.key()));
      }

      std::vector<float>& out = f.lt_features;
      out.clear();
      unsigned int v0_num_ = 0;
      unsigned int n_total = 0;
      for (const reco::VertexCompositePtrCandidate& sv : v0sSorted_) {
        if (reco::deltaR(sv, jet) > jet_radius) {  // DN :174
          continue;
        }
        ++n_total;
        if (cfg_.maxLt > v0_num_) {  // DN :175
          out.resize((v0_num_ + 1) * lt::kNFeatures, 0.f);
          float* row = &out[v0_num_ * lt::kNFeatures];

          const float v0_chi2_ = sv.vertexChi2();           // DN :188
          const float v0_ndf_ = sv.vertexNdof();            // DN :189
          const float v0_dxy_ = vertexDxy(sv, pv).value();  // DN :191

          row[lt::v0_pt] = sv.pt();                                                                           // DN :177
          row[lt::v0_px] = sv.px();                                                                           // DN :178
          row[lt::v0_py] = sv.py();                                                                           // DN :179
          row[lt::v0_pz] = sv.pz();                                                                           // DN :180
          row[lt::v0_etarel] = catchInfsAndBound(fabs(sv.eta() - jet.eta()) - 0.5, 0, -2, 0);                 // DN :183
          row[lt::v0_phirel] = catchInfsAndBound(fabs(reco::deltaPhi(sv.phi(), jet.phi())) - 0.5, 0, -2, 0);  // DN :184
          row[lt::v0_deltaR] = catchInfsAndBound(fabs(reco::deltaR(sv, jet)) - 0.5, 0, -2, 0);                // DN :185
          row[lt::v0_mass] = sv.mass();                                                                       // DN :186
          row[lt::v0_ntracks] = sv.numberOfDaughters();                                                       // DN :187
          row[lt::v0_chi2] = v0_chi2_;                                                                        // DN :188
          row[lt::v0_normchi2] = catchInfsAndBound(v0_chi2_ / v0_ndf_, 1000, -1000, 1000);                    // DN :190
          row[lt::v0_dxy] = v0_dxy_;                                                                          // DN :191
          row[lt::v0_dxyerr_raw] = catchInfs(vertexDxy(sv, pv).error(), -1);                                  // DN :193
          row[lt::v0_dxysig] = catchInfsAndBound(v0_dxy_ / vertexDxy(sv, pv).error(), 0, -1, 800);            // DN :194
          row[lt::v0_d3d] = vertexD3d(sv, pv).value();                                                        // DN :195
          row[lt::v0_d3derr_raw] = catchInfs(vertexD3d(sv, pv).error(), -1);                                  // DN :197
          row[lt::v0_d3dsig] =
              catchInfsAndBound(vertexD3d(sv, pv).value() / vertexD3d(sv, pv).error(), 0, -1, 800);  // DN :198
          row[lt::v0_costhetasvpv] = vertexDdotP(sv, pv);                                            // DN :199

          row[lt::v0_enratio] = sv.energy() / jet_uncorr_e;  // DN :202
          row[lt::v0_e] = sv.energy();                       // DN :203

          row[lt::v0_ptrel] = catchInfs(sv.pt() / jet_uncorr_pt, 0);  // DN :205
          row[lt::v0_dzToPV] = sv.vz() - pv.z();                      // DN :206

          float dauPtAsym = 0;  // DN :208-220
          float leadDauCharge = 0;
          if (sv.numberOfDaughters() >= 2) {
            const reco::Candidate* d0 = sv.daughter(0);
            const reco::Candidate* d1 = sv.daughter(1);
            const reco::Candidate* lead = d0->p() >= d1->p() ? d0 : d1;
            const reco::Candidate* sub = d0->p() >= d1->p() ? d1 : d0;
            if (lead->p() + sub->p() > 0)
              dauPtAsym = (lead->p() - sub->p()) / (lead->p() + sub->p());
            leadDauCharge = lead->charge();
          }
          row[lt::v0_dauPtAsym] = catchInfs(dauPtAsym, 0);
          row[lt::v0_leadDauCharge] = leadDauCharge;

          // Lambda sign from the proton leg, DN :222-225
          const int hypId = v0HypothesisId(sv);
          row[lt::v0_pdgId] = hypId == 310 ? 310 : (leadDauCharge < 0 ? -3122 : 3122);

          float matchedToSV = 0;  // DN :227-231
          for (const reco::CandidatePtr& dau : sv.daughterPtrVector()) {
            if (jetSvDaughters.count(DauKey(dau.id(), dau.key()))) {
              matchedToSV = 1;
              break;
            }
          }
          row[lt::v0_matchedToSV] = matchedToSV;
          const auto hypIt = pairHypotheses_.find(makeDauPairKey(sv));  // DN :232
          row[lt::v0_ksLambdaOverlap] = (hypIt != pairHypotheses_.end() && hypIt->second.size() >= 2) ? 1 : 0;

          v0_num_++;
        }
      }
      f.n_lt = v0_num_;
      f.n_lt_total = n_total;
    }

  }  // namespace v3proto
}  // namespace btagbtvdeep
