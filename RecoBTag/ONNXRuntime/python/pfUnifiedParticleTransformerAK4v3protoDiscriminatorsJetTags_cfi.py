import FWCore.ParameterSet.Config as cms

# Meta-taggers of the UParT v3 prototype, built like the UParT v2 ones (BTagProbabilityToDiscriminator, plain
# ratios of the flavour probabilities). Flavour classes of the model: b, c, uds, g, ele, mu, tau (hadronic),
# tau_ele, tau_mu. As in v2, the "BvsAll" denominator excludes the lepton and tau classes.
# The kc-weighted b-vs-all (not a plain ratio) is published by the JetTags producer itself ("BvsAllkc0p05").

_src = 'pfUnifiedParticleTransformerAK4v3protoJetTags'


def _tags(*names):
    return cms.VInputTag(*[cms.InputTag(_src, n) for n in names])


pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags = cms.EDProducer(
    'BTagProbabilityToDiscriminator',
    discriminators=cms.VPSet(
        cms.PSet(name=cms.string('BvsAll'),
                 numerator=_tags('probb'),
                 denominator=_tags('probb', 'probc', 'probuds', 'probg')),
        cms.PSet(name=cms.string('BvsL'),
                 numerator=_tags('probb'),
                 denominator=_tags('probb', 'probuds', 'probg')),
        cms.PSet(name=cms.string('BvsC'),
                 numerator=_tags('probb'),
                 denominator=_tags('probb', 'probc')),
        cms.PSet(name=cms.string('CvsL'),
                 numerator=_tags('probc'),
                 denominator=_tags('probc', 'probuds', 'probg')),
        cms.PSet(name=cms.string('CvsB'),
                 numerator=_tags('probc'),
                 denominator=_tags('probc', 'probb')),
        cms.PSet(name=cms.string('QvsG'),
                 numerator=_tags('probuds'),
                 denominator=_tags('probuds', 'probg')),
        cms.PSet(name=cms.string('TauVsJet'),
                 numerator=_tags('probtau'),
                 denominator=_tags('probtau', 'probb', 'probc', 'probuds', 'probg')),
        cms.PSet(name=cms.string('TauVsEle'),
                 numerator=_tags('probtau'),
                 denominator=_tags('probtau', 'probele')),
        cms.PSet(name=cms.string('TauVsMu'),
                 numerator=_tags('probtau'),
                 denominator=_tags('probtau', 'probmu')),
    ),
)
