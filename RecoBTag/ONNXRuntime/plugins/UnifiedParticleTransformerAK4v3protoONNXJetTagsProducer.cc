// ONNX producer for the UParT v3 prototype (v3proto). Structure follows UnifiedParticleTransformerAK4ONNXJetTagsProducer
// (UParT v2): GlobalCache<ONNXRuntime>, one run() per jet (batch 1), one JetTagCollection per published quantity,
// -1 everywhere for jets whose TagInfo is not filled.
//
// Model contract (io_spec.json of the b-hive export): six float32 inputs jet [1,4], cpf [1,Nc,64], npf [1,Nn,18],
// vtx [1,Nv,21], lt [1,Nl,27], pair [1,P,17]; every block has >= 1 row (an empty block is one zero row); outputs are
// already normalised (softmax / sigmoid inside the graph), so no softmax is applied here.

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <tuple>
#include <cmath>
#include <string>
#include <vector>

#include "DataFormats/BTauReco/interface/JetTag.h"
#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoFeatureIndex.h"
#include "DataFormats/BTauReco/interface/UnifiedParticleTransformerAK4v3protoTagInfo.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/makeRefToBaseProdFrom.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/FileInPath.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "PhysicsTools/ONNXRuntime/interface/ONNXRuntime.h"

using namespace cms::Ort;

class UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer
    : public edm::stream::EDProducer<edm::GlobalCache<ONNXRuntime>> {
public:
  explicit UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer(const edm::ParameterSet&, const ONNXRuntime*);
  ~UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer() override = default;

  static void fillDescriptions(edm::ConfigurationDescriptions&);
  static std::unique_ptr<ONNXRuntime> initializeGlobalCache(const edm::ParameterSet&);
  static void globalEndJob(const ONNXRuntime*);

  // names of the published JetTag instances (also used by the python configuration)
  static std::vector<std::string> flavourNames();
  static std::vector<std::string> chargeNames();

private:
  typedef std::vector<reco::UnifiedParticleTransformerAK4v3protoTagInfo> TagInfoCollection;
  typedef reco::JetTagCollection JetTagCollection;

  void produce(edm::Event&, const edm::EventSetup&) override;
  void make_inputs(const btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& features);
  // batched evaluation (max_batch_size > 1): jets of similar size, zero-padded to the bucket maximum
  void make_batch_inputs(const std::vector<const btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures*>& jets);
  void fill_values(
      const float* flav, const float* charge, const float* rpolar, float pi0, std::vector<float>& values) const;

  const edm::EDGetTokenT<TagInfoCollection> src_;
  const std::vector<double> kc_values_;
  const unsigned int max_batch_size_;
  std::vector<std::string> input_names_;
  std::vector<std::string> output_names_;
  std::vector<std::string> tag_names_;  // all published instances, in filling order

  std::vector<std::vector<int64_t>> input_shapes_;
  FloatArrays data_;
};

namespace {
  // class lists and counts are generated from io_spec.json (UnifiedParticleTransformerAK4v3protoFeatureIndex.h)
  constexpr unsigned int kNFlavours = btagbtvdeep::v3proto::flavour::kNClasses;
  constexpr unsigned int kNCharge = btagbtvdeep::v3proto::charge::kNClasses;

  // JetTag instance names may not contain '_': "prob" + flavour class (b, c, uds, g, ele, mu, tau, tauele, taumu),
  // "charge" + charge class with the first letter upper-cased (chargeIsBplus, chargeIsTaup1h0p, ...)
  std::string stripUnderscores(std::string name) {
    name.erase(std::remove(name.begin(), name.end(), '_'), name.end());
    return name;
  }
  // regr_jet_polar [4,3] = (log pt_gen/pt_reco, deta, dphi, log E_gen/E_reco) x (median, q16, q84)
  const std::vector<std::string> kRegressionNames = {"ptcorr", "ptreslow", "ptreshigh"};

  std::string kcName(double kc) {
    // 0.05 -> "BvsAllkc0p05" (instance names may not contain '_' or '.')
    char buf[32];
    snprintf(buf, sizeof(buf), "%.2f", kc);
    std::string s(buf);
    std::replace(s.begin(), s.end(), '.', 'p');
    return "BvsAllkc" + s;
  }
}  // namespace

std::vector<std::string> UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::flavourNames() {
  std::vector<std::string> out;
  out.reserve(btagbtvdeep::v3proto::flavour::kNClasses);
  for (const char* c : btagbtvdeep::v3proto::flavour::kClasses)
    out.push_back("prob" + stripUnderscores(c));
  return out;
}

std::vector<std::string> UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::chargeNames() {
  std::vector<std::string> out;
  out.reserve(btagbtvdeep::v3proto::charge::kNClasses);
  for (const char* c : btagbtvdeep::v3proto::charge::kClasses) {
    std::string name = stripUnderscores(c);
    name[0] = std::toupper(name[0]);
    out.push_back("charge" + name);
  }
  return out;
}

UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer(
    const edm::ParameterSet& iConfig, const ONNXRuntime* cache)
    : src_(consumes<TagInfoCollection>(iConfig.getParameter<edm::InputTag>("src"))),
      kc_values_(iConfig.getParameter<std::vector<double>>("kc_values")),
      max_batch_size_(std::max(1u, iConfig.getParameter<unsigned int>("max_batch_size"))) {
  namespace v3 = btagbtvdeep::v3proto;
  input_names_ = {v3::jet::kInputName,
                  v3::cpf::kInputName,
                  v3::npf::kInputName,
                  v3::vtx::kInputName,
                  v3::lt::kInputName,
                  v3::pair::kInputName};
  output_names_ = {v3::flavour::kOutputName, v3::charge::kOutputName, "regr_jet_polar", "tau_pi0_prob"};

  // the exported graph must expose exactly these widths (io_spec.json); fail early if the file is a different model
  for (const auto& [name, width] : std::vector<std::pair<std::string, int64_t>>{{v3::flavour::kOutputName, kNFlavours},
                                                                                {v3::charge::kOutputName, kNCharge}}) {
    const auto& shape = cache->getOutputShape(name);
    if (shape.size() != 2 || shape[1] != width)
      throw cms::Exception("InvalidModel") << "output " << name << " has an unexpected shape in the v3proto model";
  }

  tag_names_ = flavourNames();
  for (const auto& n : chargeNames())
    tag_names_.push_back(n);
  for (const auto& n : kRegressionNames)
    tag_names_.push_back(n);
  tag_names_.push_back("taupi0");
  for (double kc : kc_values_)
    tag_names_.push_back(kcName(kc));
  for (const auto& name : tag_names_)
    produces<JetTagCollection>(name);
}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::fillDescriptions(
    edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("src", edm::InputTag("pfUnifiedParticleTransformerAK4v3protoTagInfos"));
  desc.add<edm::FileInPath>("model_path",
                            edm::FileInPath("RecoBTag/Combined/data/UParTAK4/PUPPI/V02proto/UParTAK4_v3proto.onnx"));
  // kc-weighted b-vs-all, bounded form: P(b) / (P(b) + kc P(c) + (1-kc) P(uds+g))
  desc.add<std::vector<double>>("kc_values", {0.05});
  // 1 = one model call per jet (UParT v2 pattern). >1: the jets of an event are sorted by size and evaluated in
  // buckets of up to max_batch_size jets, zero-padded to the bucket maximum (padding rows are masked in-graph)
  desc.add<unsigned int>("max_batch_size", 1);
  descriptions.add("pfUnifiedParticleTransformerAK4v3protoJetTags", desc);
}

std::unique_ptr<ONNXRuntime> UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::initializeGlobalCache(
    const edm::ParameterSet& iConfig) {
  return std::make_unique<ONNXRuntime>(iConfig.getParameter<edm::FileInPath>("model_path").fullPath());
}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::globalEndJob(const ONNXRuntime* cache) {}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::make_inputs(
    const btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures& f) {
  namespace v3 = btagbtvdeep::v3proto;
  // every block has >= 1 row; an empty block is a single all-zero row (padding = E == 0)
  const int64_t n_cpf = std::max(1u, f.n_cpf);
  const int64_t n_npf = std::max(1u, f.n_npf);
  const int64_t n_vtx = std::max(1u, f.n_vtx);
  const int64_t n_lt = std::max(1u, f.n_lt);
  const int64_t n_pair = std::max(1u, f.n_pair);
  input_shapes_ = {{1, (int64_t)v3::jet::kNFeatures},
                   {1, n_cpf, (int64_t)v3::cpf::kNFeatures},
                   {1, n_npf, (int64_t)v3::npf::kNFeatures},
                   {1, n_vtx, (int64_t)v3::vtx::kNFeatures},
                   {1, n_lt, (int64_t)v3::lt::kNFeatures},
                   {1, n_pair, (int64_t)v3::pair::kNFeatures}};
  const std::vector<const std::vector<float>*> blocks = {
      &f.jet_features, &f.cpf_features, &f.npf_features, &f.vtx_features, &f.lt_features, &f.pair_features};
  data_.resize(blocks.size());
  for (size_t b = 0; b < blocks.size(); ++b) {
    size_t len = 1;
    for (auto d : input_shapes_[b])
      len *= d;
    data_[b].assign(len, 0.f);
    if (blocks[b]->size() > len)
      throw cms::Exception("LogicError") << "v3proto input block " << input_names_[b] << " is larger than its shape";
    std::copy(blocks[b]->begin(), blocks[b]->end(), data_[b].begin());
  }
}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::make_batch_inputs(
    const std::vector<const btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures*>& jets) {
  namespace v3 = btagbtvdeep::v3proto;
  const int64_t B = jets.size();
  unsigned int n[5] = {1, 1, 1, 1, 1};
  for (const auto* f : jets) {
    const unsigned int r[5] = {f->n_cpf, f->n_npf, f->n_vtx, f->n_lt, f->n_pair};
    for (int b = 0; b < 5; ++b)
      n[b] = std::max(n[b], r[b]);
  }
  const unsigned int width[6] = {v3::jet::kNFeatures,
                                 v3::cpf::kNFeatures,
                                 v3::npf::kNFeatures,
                                 v3::vtx::kNFeatures,
                                 v3::lt::kNFeatures,
                                 v3::pair::kNFeatures};
  input_shapes_ = {{B, (int64_t)width[0]},
                   {B, (int64_t)n[0], (int64_t)width[1]},
                   {B, (int64_t)n[1], (int64_t)width[2]},
                   {B, (int64_t)n[2], (int64_t)width[3]},
                   {B, (int64_t)n[3], (int64_t)width[4]},
                   {B, (int64_t)n[4], (int64_t)width[5]}};
  data_.resize(6);
  data_[0].assign(B * width[0], 0.f);
  for (int b = 0; b < 5; ++b)
    data_[b + 1].assign(B * n[b] * width[b + 1], 0.f);
  for (int64_t j = 0; j < B; ++j) {
    const auto* f = jets[j];
    std::copy(f->jet_features.begin(), f->jet_features.end(), data_[0].begin() + j * width[0]);
    const std::vector<float>* blk[5] = {
        &f->cpf_features, &f->npf_features, &f->vtx_features, &f->lt_features, &f->pair_features};
    for (int b = 0; b < 5; ++b)  // rows of jet j start at j * n[b] * width; trailing rows stay zero (padding)
      std::copy(blk[b]->begin(), blk[b]->end(), data_[b + 1].begin() + j * n[b] * width[b + 1]);
  }
}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::fill_values(
    const float* flav, const float* charge, const float* rpolar, float pi0, std::vector<float>& values) const {
  size_t k = 0;
  for (unsigned i = 0; i < kNFlavours; ++i)
    values[k++] = flav[i];
  for (unsigned i = 0; i < kNCharge; ++i)
    values[k++] = charge[i];
  // pt correction = exp(regr_jet_polar[0][q]), q = median, q16, q84
  values[k++] = std::exp(rpolar[0]);
  values[k++] = std::exp(rpolar[1]);
  values[k++] = std::exp(rpolar[2]);
  values[k++] = pi0;
  const float pb = flav[0], pc = flav[1], plight = flav[2] + flav[3];
  for (double kc : kc_values_) {
    const float den = pb + kc * pc + (1. - kc) * plight;
    values[k++] = den > 0 ? pb / den : -1.f;
  }
}

void UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer::produce(edm::Event& iEvent,
                                                                      const edm::EventSetup& iSetup) {
  edm::Handle<TagInfoCollection> tag_infos;
  iEvent.getByToken(src_, tag_infos);

  std::vector<std::unique_ptr<JetTagCollection>> output_tags;
  if (!tag_infos->empty()) {
    auto jet_ref = tag_infos->begin()->jet();
    auto ref2prod = edm::makeRefToBaseProdFrom(jet_ref, iEvent);
    for (std::size_t i = 0; i < tag_names_.size(); i++)
      output_tags.emplace_back(std::make_unique<JetTagCollection>(ref2prod));
  } else {
    for (std::size_t i = 0; i < tag_names_.size(); i++)
      output_tags.emplace_back(std::make_unique<JetTagCollection>());
  }

  std::vector<std::vector<float>> values(tag_infos->size(), std::vector<float>(tag_names_.size(), -1.0));
  if (max_batch_size_ <= 1) {
    // one call per jet (UParT v2 pattern)
    for (unsigned jet_n = 0; jet_n < tag_infos->size(); ++jet_n) {
      const auto& taginfo = (*tag_infos)[jet_n];
      if (!taginfo.features().is_filled)
        continue;
      make_inputs(taginfo.features());
      const auto outputs = globalCache()->run(input_names_, data_, input_shapes_, output_names_, 1);
      if (outputs[0].size() != kNFlavours || outputs[1].size() != kNCharge || outputs[2].size() != 12 ||
          outputs[3].size() != 1)
        throw cms::Exception("RuntimeError") << "unexpected v3proto output sizes";
      fill_values(outputs[0].data(), outputs[1].data(), outputs[2].data(), outputs[3][0], values[jet_n]);
    }
  } else {
    // buckets of jets of similar size: sort the filled jets by (cpf, npf, pair) rows, cut into groups
    std::vector<unsigned> order;
    for (unsigned jet_n = 0; jet_n < tag_infos->size(); ++jet_n)
      if ((*tag_infos)[jet_n].features().is_filled)
        order.push_back(jet_n);
    std::stable_sort(order.begin(), order.end(), [&](unsigned a, unsigned b) {
      const auto& fa = (*tag_infos)[a].features();
      const auto& fb = (*tag_infos)[b].features();
      return std::tie(fa.n_cpf, fa.n_npf, fa.n_pair) < std::tie(fb.n_cpf, fb.n_npf, fb.n_pair);
    });
    for (size_t first = 0; first < order.size(); first += max_batch_size_) {
      const size_t last = std::min(order.size(), first + max_batch_size_);
      std::vector<const btagbtvdeep::UnifiedParticleTransformerAK4v3protoFeatures*> jets;
      for (size_t i = first; i < last; ++i)
        jets.push_back(&(*tag_infos)[order[i]].features());
      make_batch_inputs(jets);
      const int64_t B = jets.size();
      const size_t nb = jets.size();
      const auto outputs = globalCache()->run(input_names_, data_, input_shapes_, output_names_, B);
      if (outputs[0].size() != nb * kNFlavours || outputs[1].size() != nb * kNCharge || outputs[2].size() != nb * 12 ||
          outputs[3].size() != nb)
        throw cms::Exception("RuntimeError") << "unexpected v3proto batched output sizes";
      for (size_t j = 0; j < nb; ++j)
        fill_values(outputs[0].data() + j * kNFlavours,
                    outputs[1].data() + j * kNCharge,
                    outputs[2].data() + j * 12,
                    outputs[3][j],
                    values[order[first + j]]);
    }
  }
  for (unsigned jet_n = 0; jet_n < tag_infos->size(); ++jet_n) {
    const auto& jet_ref = tag_infos->at(jet_n).jet();
    for (std::size_t i = 0; i < tag_names_.size(); i++)
      (*(output_tags[i]))[jet_ref] = values[jet_n][i];
  }

  for (std::size_t i = 0; i < tag_names_.size(); ++i)
    iEvent.put(std::move(output_tags[i]), tag_names_[i]);
}

DEFINE_FWK_MODULE(UnifiedParticleTransformerAK4v3protoONNXJetTagsProducer);
