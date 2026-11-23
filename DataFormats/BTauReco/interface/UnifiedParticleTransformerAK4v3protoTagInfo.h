#ifndef DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoTagInfo_h
#define DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoTagInfo_h

#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatures.h"
#include "DataFormats/BTauReco/interface/FeaturesTagInfo.h"

namespace reco {

  typedef FeaturesTagInfo<btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures>
      UnifiedParticleTransformerAK4v3protoTagInfo;

  DECLARE_EDM_REFS(UnifiedParticleTransformerAK4v3protoTagInfo)

}  // namespace reco

#endif  // DataFormats_BTauReco_UnifiedParticleTransformerAK4v3protoTagInfo_h
