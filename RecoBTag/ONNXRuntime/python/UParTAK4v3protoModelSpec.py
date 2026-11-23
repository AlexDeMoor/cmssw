# GENERATED FILE - do not edit by hand (RecoBTag/FeatureTools/test/UParTAK4v3proto/generate_feature_index.py)
# model ParticleTransformer2_EdgeFSAuxL2_regmdn_std_det, checkpoint sha256 acb9fb7a5ae03cadfab92cc60f676be6569e2298842b1535d29f01e1bf123d2d

FLAVOUR_CLASSES = ['b', 'c', 'uds', 'g', 'ele', 'mu', 'tau', 'tau_ele', 'tau_mu']
CHARGE_CLASSES = ['isG_charge', 'isPHOTON_charge', 'isUplus', 'isUminus', 'isDplus', 'isDminus', 'isSplus', 'isSminus', 'isBplus', 'isBminus', 'isB0', 'isB0bar', 'isCplus', 'isCminus', 'isC0', 'isC0bar', 'isBBplus2', 'isBBminus2', 'isBB0', 'isCCplus2', 'isCCminus2', 'isCC0', 'isMUplus', 'isMUminus', 'isELEplus', 'isELEminus', 'isTaup1h0p_', 'isTaup1h1p_', 'isTaup1h2p_', 'isTaup3h0p_', 'isTaup3h1p_', 'isTaum1h0p_', 'isTaum1h1p_', 'isTaum1h2p_', 'isTaum3h0p_', 'isTaum3h1p_', 'isChargeUndefined', 'isTaupele_', 'isTaumele_', 'isTaupmu_', 'isTaummu_']


def flavourInstance(c):
    # JetTag instance of a flavour probability (as UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer)
    return 'prob' + c.replace('_', '')


def chargeInstance(c):
    # JetTag instance of a charge-class probability (as UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer)
    n = c.replace('_', '')
    return 'charge' + n[0].upper() + n[1:]


def kcInstance(kc):
    return 'BvsAllkc' + ('%.2f' % kc).replace('.', 'p')
