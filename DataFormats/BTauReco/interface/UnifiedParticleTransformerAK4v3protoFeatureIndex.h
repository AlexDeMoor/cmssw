// GENERATED FILE - do not edit by hand.
// Source: io_spec.json of the UParT v3 prototype export
//   model      : ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det (config UParT_v3_run3_merged_fullsplit, opset 18)
//   checkpoint : sha256 acb9fb7a5ae03cadfab92cc60f676be6569e2298842b1535d29f01e1bf123d2d
// Generator: RecoBTag/FeatureTools/test/UParTAK4v3proto/generate_feature_index.py
#ifndef DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatureIndex_h
#define DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoFeatureIndex_h

#include <array>

namespace btagbtvdeep {
  namespace v3proto {

    constexpr const char* kModelName = "ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det";
    constexpr const char* kCheckpointSha256 = "acb9fb7a5ae03cadfab92cc60f676be6569e2298842b1535d29f01e1bf123d2d";

    // input 'jet': shape ['batch', 4]
    namespace jet {
      constexpr const char* kInputName = "jet";
      constexpr unsigned int kNFeatures = 4;
      enum Index : unsigned int {
        jet_pt = 0,
        jet_eta = 1,
        jet_phi = 2,
        jet_energy = 3,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "jet_pt",
          "jet_eta",
          "jet_phi",
          "jet_energy",
      }};
    }  // namespace jet

    // input 'cpf': shape ['batch', 'n_cpf', 64]
    namespace cpf {
      constexpr const char* kInputName = "cpf";
      constexpr unsigned int kNFeatures = 64;
      constexpr unsigned int kMaxRows = 32;  // trained maximum (rows beyond are dropped in-graph)
      enum Index : unsigned int {
        Cpfcan_pt = 0,
        Cpfcan_BtagPf_trackEtaRel = 1,
        Cpfcan_BtagPf_trackPtRel = 2,
        Cpfcan_BtagPf_trackPPar = 3,
        Cpfcan_BtagPf_trackDeltaR = 4,
        Cpfcan_BtagPf_trackPParRatio = 5,
        Cpfcan_BtagPf_trackSip2dVal = 6,
        Cpfcan_BtagPf_trackSip2dSig = 7,
        Cpfcan_BtagPf_trackSip3dVal = 8,
        Cpfcan_BtagPf_trackSip3dSig = 9,
        Cpfcan_BtagPf_trackJetDistVal = 10,
        Cpfcan_ptrel = 11,
        Cpfcan_qdotp = 12,
        Cpfcan_qoverp = 13,
        Cpfcan_drminsv = 14,
        Cpfcan_distminsv2 = 15,
        Cpfcan_VTX_ass = 16,
        Cpfcan_chi2 = 17,
        Cpfcan_quality = 18,
        Cpfcan_charge = 19,
        Cpfcan_dz = 20,
        Cpfcan_BtagPf_trackDecayLen = 21,
        Cpfcan_HadFrac = 22,
        Cpfcan_CaloFrac = 23,
        Cpfcan_pdgID = 24,
        Cpfcan_lostInnerHits = 25,
        Cpfcan_numberOfPixelHits = 26,
        Cpfcan_numberOfStripHits = 27,
        Cpfcan_tau_signal = 28,
        Cpfcan_puppiw = 29,
        Cpfcan_dxy = 30,
        Cpfcan_dzsig = 31,
        Cpfcan_dzerrinv = 32,
        Cpfcan_dzAssociatedPV = 33,
        Cpfcan_trackHighPurity = 34,
        Cpfcan_numberOfHits = 35,
        Cpfcan_numberOfPixelLayers = 36,
        Cpfcan_numberOfTrackerLayers = 37,
        Cpfcan_numberOfStripLayers = 38,
        Cpfcan_ptErr = 39,
        Cpfcan_trkAlgo = 40,
        Cpfcan_puppiwNoLep = 41,
        Cpfcan_firsthit_subdet = 42,
        Cpfcan_firsthit_layer = 43,
        Cpfcan_firsthit_valid = 44,
        Cpfcan_matchedToSV = 45,
        Cpfcan_erel = 46,
        Cpfcan_etarel = 47,
        Cpfcan_phirel = 48,
        Cpfcan_deltaR = 49,
        Cpfcan_dxysig = 50,
        Cpfcan_dxyerrinv = 51,
        Cpfcan_fromPV = 52,
        Cpfcan_qp = 53,
        Cpfcan_distminsv = 54,
        Cpfcan_ECaloDiff = 55,
        Cpfcan_BtagPf_trackMomentum = 56,
        Cpfcan_BtagPf_trackEta = 57,
        Cpfcan_BtagPf_trackPtRatio = 58,
        Cpfcan_isLostTrack = 59,
        Cpfcan_px = 60,
        Cpfcan_py = 61,
        Cpfcan_pz = 62,
        Cpfcan_e = 63,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "Cpfcan_pt",
          "Cpfcan_BtagPf_trackEtaRel",
          "Cpfcan_BtagPf_trackPtRel",
          "Cpfcan_BtagPf_trackPPar",
          "Cpfcan_BtagPf_trackDeltaR",
          "Cpfcan_BtagPf_trackPParRatio",
          "Cpfcan_BtagPf_trackSip2dVal",
          "Cpfcan_BtagPf_trackSip2dSig",
          "Cpfcan_BtagPf_trackSip3dVal",
          "Cpfcan_BtagPf_trackSip3dSig",
          "Cpfcan_BtagPf_trackJetDistVal",
          "Cpfcan_ptrel",
          "Cpfcan_qdotp",
          "Cpfcan_qoverp",
          "Cpfcan_drminsv",
          "Cpfcan_distminsv2",
          "Cpfcan_VTX_ass",
          "Cpfcan_chi2",
          "Cpfcan_quality",
          "Cpfcan_charge",
          "Cpfcan_dz",
          "Cpfcan_BtagPf_trackDecayLen",
          "Cpfcan_HadFrac",
          "Cpfcan_CaloFrac",
          "Cpfcan_pdgID",
          "Cpfcan_lostInnerHits",
          "Cpfcan_numberOfPixelHits",
          "Cpfcan_numberOfStripHits",
          "Cpfcan_tau_signal",
          "Cpfcan_puppiw",
          "Cpfcan_dxy",
          "Cpfcan_dzsig",
          "Cpfcan_dzerrinv",
          "Cpfcan_dzAssociatedPV",
          "Cpfcan_trackHighPurity",
          "Cpfcan_numberOfHits",
          "Cpfcan_numberOfPixelLayers",
          "Cpfcan_numberOfTrackerLayers",
          "Cpfcan_numberOfStripLayers",
          "Cpfcan_ptErr",
          "Cpfcan_trkAlgo",
          "Cpfcan_puppiwNoLep",
          "Cpfcan_firsthit_subdet",
          "Cpfcan_firsthit_layer",
          "Cpfcan_firsthit_valid",
          "Cpfcan_matchedToSV",
          "Cpfcan_erel",
          "Cpfcan_etarel",
          "Cpfcan_phirel",
          "Cpfcan_deltaR",
          "Cpfcan_dxysig",
          "Cpfcan_dxyerrinv",
          "Cpfcan_fromPV",
          "Cpfcan_qp",
          "Cpfcan_distminsv",
          "Cpfcan_ECaloDiff",
          "Cpfcan_BtagPf_trackMomentum",
          "Cpfcan_BtagPf_trackEta",
          "Cpfcan_BtagPf_trackPtRatio",
          "Cpfcan_isLostTrack",
          "Cpfcan_px",
          "Cpfcan_py",
          "Cpfcan_pz",
          "Cpfcan_e",
      }};
    }  // namespace cpf

    // input 'npf': shape ['batch', 'n_npf', 18]
    namespace npf {
      constexpr const char* kInputName = "npf";
      constexpr unsigned int kNFeatures = 18;
      constexpr unsigned int kMaxRows = 20;  // trained maximum (rows beyond are dropped in-graph)
      enum Index : unsigned int {
        Npfcan_pt = 0,
        Npfcan_ptrel = 1,
        Npfcan_etarel = 2,
        Npfcan_phirel = 3,
        Npfcan_deltaR = 4,
        Npfcan_isGamma = 5,
        Npfcan_HadFrac = 6,
        Npfcan_drminsv = 7,
        Npfcan_tau_signal = 8,
        Npfcan_puppiw = 9,
        Npfcan_puppiwNoLep = 10,
        Npfcan_erel = 11,
        Npfcan_CaloFrac = 12,
        Npfcan_ECaloDiff = 13,
        Npfcan_px = 14,
        Npfcan_py = 15,
        Npfcan_pz = 16,
        Npfcan_e = 17,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "Npfcan_pt",
          "Npfcan_ptrel",
          "Npfcan_etarel",
          "Npfcan_phirel",
          "Npfcan_deltaR",
          "Npfcan_isGamma",
          "Npfcan_HadFrac",
          "Npfcan_drminsv",
          "Npfcan_tau_signal",
          "Npfcan_puppiw",
          "Npfcan_puppiwNoLep",
          "Npfcan_erel",
          "Npfcan_CaloFrac",
          "Npfcan_ECaloDiff",
          "Npfcan_px",
          "Npfcan_py",
          "Npfcan_pz",
          "Npfcan_e",
      }};
    }  // namespace npf

    // input 'vtx': shape ['batch', 'n_vtx', 21]
    namespace vtx {
      constexpr const char* kInputName = "vtx";
      constexpr unsigned int kNFeatures = 21;
      constexpr unsigned int kMaxRows = 6;  // trained maximum (rows beyond are dropped in-graph)
      enum Index : unsigned int {
        sv_pt = 0,
        sv_deltaR = 1,
        sv_mass = 2,
        sv_ntracks = 3,
        sv_etarel = 4,
        sv_phirel = 5,
        sv_chi2 = 6,
        sv_normchi2 = 7,
        sv_dxy = 8,
        sv_dxysig = 9,
        sv_d3d = 10,
        sv_d3dsig = 11,
        sv_costhetasvpv = 12,
        sv_enratio = 13,
        sv_ptrel = 14,
        sv_masscor = 15,
        sv_dzToPV = 16,
        sv_px = 17,
        sv_py = 18,
        sv_pz = 19,
        sv_e = 20,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "sv_pt",       "sv_deltaR",  "sv_mass",   "sv_ntracks", "sv_etarel", "sv_phirel",       "sv_chi2",
          "sv_normchi2", "sv_dxy",     "sv_dxysig", "sv_d3d",     "sv_d3dsig", "sv_costhetasvpv", "sv_enratio",
          "sv_ptrel",    "sv_masscor", "sv_dzToPV", "sv_px",      "sv_py",     "sv_pz",           "sv_e",
      }};
    }  // namespace vtx

    // input 'lt': shape ['batch', 'n_lt', 27]
    namespace lt {
      constexpr const char* kInputName = "lt";
      constexpr unsigned int kNFeatures = 27;
      constexpr unsigned int kMaxRows = 6;  // trained maximum (rows beyond are dropped in-graph)
      enum Index : unsigned int {
        v0_pt = 0,
        v0_ptrel = 1,
        v0_deltaR = 2,
        v0_etarel = 3,
        v0_phirel = 4,
        v0_mass = 5,
        v0_ntracks = 6,
        v0_chi2 = 7,
        v0_normchi2 = 8,
        v0_dxy = 9,
        v0_dxysig = 10,
        v0_d3d = 11,
        v0_d3dsig = 12,
        v0_dxyerr_raw = 13,
        v0_d3derr_raw = 14,
        v0_costhetasvpv = 15,
        v0_enratio = 16,
        v0_dzToPV = 17,
        v0_pdgId = 18,
        v0_dauPtAsym = 19,
        v0_leadDauCharge = 20,
        v0_matchedToSV = 21,
        v0_ksLambdaOverlap = 22,
        v0_px = 23,
        v0_py = 24,
        v0_pz = 25,
        v0_e = 26,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "v0_pt",
          "v0_ptrel",
          "v0_deltaR",
          "v0_etarel",
          "v0_phirel",
          "v0_mass",
          "v0_ntracks",
          "v0_chi2",
          "v0_normchi2",
          "v0_dxy",
          "v0_dxysig",
          "v0_d3d",
          "v0_d3dsig",
          "v0_dxyerr_raw",
          "v0_d3derr_raw",
          "v0_costhetasvpv",
          "v0_enratio",
          "v0_dzToPV",
          "v0_pdgId",
          "v0_dauPtAsym",
          "v0_leadDauCharge",
          "v0_matchedToSV",
          "v0_ksLambdaOverlap",
          "v0_px",
          "v0_py",
          "v0_pz",
          "v0_e",
      }};
    }  // namespace lt

    // input 'pair': shape ['batch', 'n_pair', 17]
    namespace pair {
      constexpr const char* kInputName = "pair";
      constexpr unsigned int kNFeatures = 17;
      constexpr unsigned int kMaxRows = 300;  // trained maximum (rows beyond are dropped in-graph)
      enum Index : unsigned int {
        pair_pca_distpv = 0,
        pair_pca_distance = 1,
        pair_dotprod1 = 2,
        pair_dotprod2 = 3,
        pair_pca_dist1 = 4,
        pair_pca_dist2 = 5,
        pair_pca_jetAxis_dist = 6,
        pair_pca_jetAxis_dotprod = 7,
        pair_pca_jetAxis_dEta = 8,
        pair_pca_jetAxis_dPhi = 9,
        pair_valid = 10,
        pair_chargeProd = 11,
        pair_pca_significance = 12,
        pair_dotprod12_2D = 13,
        pair_dotprod12_2DV = 14,
        pair_dotprod12_3D = 15,
        pair_dotprod12_3DV = 16,
      };
      constexpr std::array<const char*, kNFeatures> kNames = {{
          "pair_pca_distpv",
          "pair_pca_distance",
          "pair_dotprod1",
          "pair_dotprod2",
          "pair_pca_dist1",
          "pair_pca_dist2",
          "pair_pca_jetAxis_dist",
          "pair_pca_jetAxis_dotprod",
          "pair_pca_jetAxis_dEta",
          "pair_pca_jetAxis_dPhi",
          "pair_valid",
          "pair_chargeProd",
          "pair_pca_significance",
          "pair_dotprod12_2D",
          "pair_dotprod12_2DV",
          "pair_dotprod12_3D",
          "pair_dotprod12_3DV",
      }};
    }  // namespace pair

    // output 'flavour_probs': softmax over ['b', 'c', 'uds', 'g', 'ele', 'mu', 'tau', 'tau...
    namespace flavour {
      constexpr const char* kOutputName = "flavour_probs";
      constexpr unsigned int kNClasses = 9;
      constexpr std::array<const char*, kNClasses> kClasses = {{
          "b",
          "c",
          "uds",
          "g",
          "ele",
          "mu",
          "tau",
          "tau_ele",
          "tau_mu",
      }};
    }  // namespace flavour

    // output 'charge_probs': softmax over the jet-charge / tau decay-mode classes ['isG_c...
    namespace charge {
      constexpr const char* kOutputName = "charge_probs";
      constexpr unsigned int kNClasses = 41;
      constexpr std::array<const char*, kNClasses> kClasses = {{
          "isG_charge",  "isPHOTON_charge",   "isUplus",     "isUminus",    "isDplus",     "isDminus",    "isSplus",
          "isSminus",    "isBplus",           "isBminus",    "isB0",        "isB0bar",     "isCplus",     "isCminus",
          "isC0",        "isC0bar",           "isBBplus2",   "isBBminus2",  "isBB0",       "isCCplus2",   "isCCminus2",
          "isCC0",       "isMUplus",          "isMUminus",   "isELEplus",   "isELEminus",  "isTaup1h0p_", "isTaup1h1p_",
          "isTaup1h2p_", "isTaup3h0p_",       "isTaup3h1p_", "isTaum1h0p_", "isTaum1h1p_", "isTaum1h2p_", "isTaum3h0p_",
          "isTaum3h1p_", "isChargeUndefined", "isTaupele_",  "isTaumele_",  "isTaupmu_",   "isTaummu_",
      }};
    }  // namespace charge

  }  // namespace v3proto
}  // namespace btagbtvdeep

#endif
