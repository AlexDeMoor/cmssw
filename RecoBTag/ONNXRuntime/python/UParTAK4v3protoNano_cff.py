"""nanoAOD customisation adding the UParT v3 prototype (v3proto) to the AK4 PUPPI jet table.

    cmsDriver.py ... --step NANO --customise RecoBTag/ONNXRuntime/UParTAK4v3protoNano_cff.nanoAOD_addUParTAK4v3proto

The default nano is untouched unless this customisation is applied.

Wiring (same scheme as nanoAOD_addDeepInfoAK4 for UParT v2/V1 in PhysicsTools/NanoAOD/python/jetsAK4_Puppi_cff.py):
the tagger runs on slimmedJetsPuppi with the JEC undone (as updateJetCollection does for b-tagging), and nano's
jet chain (jetPuppiCorrFactorsNano, updatedJetsPuppi) is pointed at that collection so that updatedJetsPuppi can
attach the v3proto JetTags (keyed to it) next to the MiniAOD taggers, then re-applies the nano JEC as usual.

All variables are -1 for jets without a valid prediction (|eta| > 2.5, or no primary vertex in the event).
"""
import FWCore.ParameterSet.Config as cms

from PhysicsTools.NanoAOD.common_cff import Var
from RecoBTag.ONNXRuntime.UParTAK4v3protoModelSpec import CHARGE_CLASSES, FLAVOUR_CLASSES, chargeInstance, flavourInstance

_TAGS = 'pfUnifiedParticleTransformerAK4v3protoJetTags'
_DISC = 'pfUnifiedParticleTransformerAK4v3protoDiscriminatorsJetTags'
_PREFIX = 'btagUParT_v3proto_AK4'
_DOMAIN = ' [UParT v3 prototype; training domain: raw jet pt 10-937 GeV, |eta| < 2.5]'


def _guarded(tag):
    # same -1 protection as the UParT v2 variables
    return "?bDiscriminator('%s')>0?bDiscriminator('%s'):-1" % (tag, tag)


def _v3protoVariables():
    v = cms.PSet()
    # headline taggers (meta-discriminators, plain probability ratios as in v2)
    disc = [('B', 'BvsAll', 'b vs (c+uds+g); leptons and taus excluded as in UParT v2 btagUParTAK4B'),
            ('BvsL', 'BvsL', 'b vs (uds+g)'),
            ('BvsC', 'BvsC', 'b vs c'),
            ('CvL', 'CvsL', 'c vs (uds+g)'),
            ('CvB', 'CvsB', 'c vs b'),
            ('QvG', 'QvsG', 'uds vs g'),
            ('TauVJet', 'TauVsJet', 'hadronic tau vs (b+c+uds+g)'),
            ('TauVEle', 'TauVsEle', 'hadronic tau vs electron'),
            ('TauVMu', 'TauVsMu', 'hadronic tau vs muon')]
    for name, inst, doc in disc:
        setattr(v, _PREFIX + name, Var(_guarded('%s:%s' % (_DISC, inst)), float, precision=12, doc=doc + _DOMAIN))
    # kc-weighted b vs all, bounded form b/(b + kc c + (1-kc)(uds+g)), monotonic in the b-hive kc discriminant
    setattr(v, _PREFIX + 'BvsAll_kc0p05',
            Var(_guarded('%s:BvsAllkc0p05' % _TAGS), float, precision=12,
                doc='b / (b + 0.05 c + 0.95 (uds+g)), kc-weighted b vs all' + _DOMAIN))
    # raw flavour probabilities
    for c in FLAVOUR_CLASSES:
        setattr(v, _PREFIX + 'prob' + c.replace('_', ''),
                Var("bDiscriminator('%s:%s')" % (_TAGS, flavourInstance(c)), float, precision=12,
                    doc='raw probability of the %s class' % c + _DOMAIN))
    # jet-charge / tau decay-mode class probabilities (all 41, names from io_spec.json)
    for c in CHARGE_CLASSES:
        name = c.rstrip('_').replace('_charge', '')
        setattr(v, _PREFIX + 'Charge_' + name,
                Var("bDiscriminator('%s:%s')" % (_TAGS, chargeInstance(c)), float, precision=12,
                    doc='jet-charge / tau decay-mode class probability %s' % c + _DOMAIN))
    # derived b- and c-hadron charge variables (from the charge classes above); -1 when undefined
    def bd(c):
        return "bDiscriminator('%s:%s')" % (_TAGS, chargeInstance(c))

    def ssum(classes):
        return '(' + '+'.join(bd(c) for c in classes) + ')'

    def ratio(num, den, name, doc):
        setattr(v, _PREFIX + name,
                Var("?%s>0?%s/%s:-1" % (ssum(den), ssum(num), ssum(den)), float, precision=12, doc=doc + _DOMAIN))

    for q, Q in (('B', 'b'), ('C', 'c')):
        fam = ['is%splus' % Q.upper(), 'is%sminus' % Q.upper(), 'is%s0' % Q.upper(), 'is%s0bar' % Q.upper(),
               'is%s%splus2' % (Q.upper(), Q.upper()), 'is%s%sminus2' % (Q.upper(), Q.upper()), 'is%s%s0' % (Q.upper(), Q.upper())]
        assert all(c in CHARGE_CLASSES for c in fam), fam
        plus, minus, neu, neubar, pp2, mm2, neu2 = fam
        setattr(v, _PREFIX + 'Charge%s_sum' % q,
                Var("?%s>=0?%s:-1" % (ssum(fam), ssum(fam)), float, precision=12,
                    doc='sum of the %s-hadron charge-class probabilities (%s)' % (Q, ', '.join(fam)) + _DOMAIN))
        ratio([plus], [plus, minus], 'Charge%s_%splusVs%sminus' % (q, q, q),
              'P(%s) / (P(%s) + P(%s))' % (plus, plus, minus))
        ratio([neu], [neu, neubar], 'Charge%s_%s0Vs%s0bar' % (q, q, q),
              'P(%s) / (P(%s) + P(%s))' % (neu, neu, neubar))
        ratio([pp2], [pp2, mm2], 'Charge%s_%s%splus2Vs%s%sminus2' % (q, q, q, q, q),
              'P(%s) / (P(%s) + P(%s))' % (pp2, pp2, mm2))
        ratio([plus, pp2], [plus, pp2, minus, mm2], 'Charge%s_posVsNeg' % q,
              'positive vs negative %s-hadron charge: (P(%s)+P(%s)) / (P(%s)+P(%s)+P(%s)+P(%s))'
              % (Q, plus, pp2, plus, pp2, minus, mm2))

    # regression, conventions of the UParT v2 variables
    setattr(v, _PREFIX + 'RegPtRawCorr',
            Var(_guarded('%s:ptcorr' % _TAGS), float, precision=10,
                doc='pt correction relative to the raw jet pt, exp(median of log pt_gen/pt_reco)' + _DOMAIN))
    setattr(v, _PREFIX + 'RegPtRawRes',
            Var("?(bDiscriminator('{t}:ptreshigh')+bDiscriminator('{t}:ptreslow'))>0?"
                "0.5*(bDiscriminator('{t}:ptreshigh')-bDiscriminator('{t}:ptreslow')):-1".format(t=_TAGS),
                float, precision=10,
                doc='pt resolution estimator, (q84 - q16)/2 of the pt correction' + _DOMAIN))
    setattr(v, _PREFIX + 'TauPi0',
            Var(_guarded('%s:taupi0' % _TAGS), float, precision=10,
                doc='P(the hadronic tau has a pi0)' + _DOMAIN))
    return v


def nanoAOD_addUParTAK4v3proto(process, jetInput='raw'):
    """jetInput='raw' (default): jets with the JEC undone, as UParT v2 runs inside updateJetCollection.
    jetInput='trainingJEC': the training-ntuple jets (JEC re-applied as in the DeepNtuplizer driver); the inputs
    then reproduce the training ntuple bit for bit. Use nanoAOD_addUParTAK4v3protoTrainingJEC with cmsDriver."""
    process.load('RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff')
    taggerJets = 'updatedPatJetsUParTAK4v3protoRaw'
    if jetInput == 'trainingJEC':
        from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff import switchToTrainingJEC
        taggerJets = switchToTrainingJEC(process)
    elif jetInput != 'raw':
        raise ValueError("jetInput must be 'raw' or 'trainingJEC'")
    if not hasattr(process, 'TransientTrackBuilderESProducer'):
        process.load('TrackingTools.TransientTrack.TransientTrackBuilder_cfi')
    from RecoBTag.ONNXRuntime.pfUnifiedParticleTransformerAK4v3proto_cff import \
        _pfUnifiedParticleTransformerAK4v3protoJetTagsAll as _all

    # nano's jet chain starts from the jets the tagger ran on (as nanoAOD_addDeepInfoAK4 does for v2)
    process.jetPuppiCorrFactorsNano.src = taggerJets
    process.updatedJetsPuppi.jetSource = taggerJets
    process.updatedJetsPuppi.addBTagInfo = True
    process.updatedJetsPuppi.addDiscriminators = True
    process.updatedJetsPuppi.discriminatorSources = cms.VInputTag(*[cms.InputTag(*t.split(':')) for t in _all])
    process.updatedJetsPuppi.addTagInfos = False

    for name in _v3protoVariables().parameterNames_():
        setattr(process.jetPuppiTable.variables, name, getattr(_v3protoVariables(), name))

    process.jetPuppiTask.add(process.pfUnifiedParticleTransformerAK4v3protoFromMiniAODTask)
    return process


def nanoAOD_addUParTAK4v3protoTrainingJEC(process):
    return nanoAOD_addUParTAK4v3proto(process, jetInput='trainingJEC')
