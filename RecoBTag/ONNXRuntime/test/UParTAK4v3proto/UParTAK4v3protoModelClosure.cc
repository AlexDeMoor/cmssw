// V1 model closure for the UParT v3 prototype: runs every case of the b-hive export's test vectors through CMSSW's
// cms::Ort::ONNXRuntime (the same class the JetTags producer uses) and compares all outputs with the ORT outputs
// stored at export time. Pass: every value within |a-b| <= atol + rtol*|b|, probabilities sum to 1.
// Input: JSON written by npz_to_json.py. Runs once in beginJob (use an EmptySource with maxEvents=1).

#include <cmath>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/FileInPath.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "PhysicsTools/ONNXRuntime/interface/ONNXRuntime.h"

class UParTAK4v3protoModelClosure : public edm::one::EDAnalyzer<> {
public:
  explicit UParTAK4v3protoModelClosure(const edm::ParameterSet& cfg)
      : model_(cfg.getParameter<edm::FileInPath>("model_path").fullPath()),
        vectors_(cfg.getParameter<std::string>("vectors")),
        summary_(cfg.getParameter<std::string>("summary")),
        atol_(cfg.getParameter<double>("atol")),
        rtol_(cfg.getParameter<double>("rtol")) {}

private:
  void beginJob() override;
  void analyze(const edm::Event&, const edm::EventSetup&) override {}

  const std::string model_, vectors_, summary_;
  const double atol_, rtol_;
};

void UParTAK4v3protoModelClosure::beginJob() {
  using nlohmann::json;
  std::ifstream in(vectors_);
  if (!in)
    throw cms::Exception("FileOpenError") << "cannot open " << vectors_;
  json doc;
  in >> doc;

  cms::Ort::ONNXRuntime ort(model_);
  const std::vector<std::string> input_names = doc["inputs"].get<std::vector<std::string>>();
  const std::vector<std::string> output_names = doc["outputs"].get<std::vector<std::string>>();

  json out;
  out["model_path"] = model_;
  out["atol"] = atol_;
  out["rtol"] = rtol_;
  bool all_pass = true;
  std::map<std::string, double> worst_usage, worst_abs;
  double worst_prob_sum_dev = 0;

  for (const auto& c : doc["cases"]) {
    cms::Ort::FloatArrays data;
    std::vector<std::vector<int64_t>> shapes;
    for (const auto& n : input_names) {
      data.push_back(c["inputs"][n]["data"].get<std::vector<float>>());
      shapes.push_back(c["inputs"][n]["shape"].get<std::vector<int64_t>>());
    }
    const int64_t batch = c["batch"].get<int64_t>();
    const auto res = ort.run(input_names, data, shapes, output_names, batch);

    json cres;
    bool case_pass = true;
    for (size_t o = 0; o < output_names.size(); ++o) {
      const auto exp = c["outputs"][output_names[o]]["data"].get<std::vector<float>>();
      const auto& got = res[o];
      double maxusage = 0, maxabs = 0;
      bool sizeok = exp.size() == got.size();
      if (sizeok) {
        for (size_t i = 0; i < exp.size(); ++i) {
          const double d = std::abs((double)got[i] - (double)exp[i]);
          const double usage = d / (atol_ + rtol_ * std::abs((double)exp[i]));
          if (!std::isfinite(got[i]))
            maxusage = 1e30;
          maxusage = std::max(maxusage, usage);
          maxabs = std::max(maxabs, d);
        }
      }
      const bool pass = sizeok && maxusage <= 1.0;
      case_pass &= pass;
      cres[output_names[o]] = {{"size_ok", sizeok}, {"max_abs_diff", maxabs}, {"max_usage", maxusage}, {"pass", pass}};
      worst_usage[output_names[o]] = std::max(worst_usage[output_names[o]], sizeok ? maxusage : 1e30);
      worst_abs[output_names[o]] = std::max(worst_abs[output_names[o]], maxabs);
    }
    // probabilities sum to 1 (per jet)
    for (const std::string pname : {"flavour_probs", "charge_probs"}) {
      for (size_t o = 0; o < output_names.size(); ++o) {
        if (output_names[o] != pname)
          continue;
        const size_t width = res[o].size() / batch;
        for (int64_t b = 0; b < batch; ++b) {
          double s = 0;
          for (size_t i = 0; i < width; ++i)
            s += res[o][b * width + i];
          worst_prob_sum_dev = std::max(worst_prob_sum_dev, std::abs(s - 1.0));
        }
      }
    }
    cres["pass"] = case_pass;
    cres["batch"] = batch;
    out["cases"][c["name"].get<std::string>()] = cres;
    all_pass &= case_pass;
  }
  const bool sum_ok = worst_prob_sum_dev < 1e-5;
  out["worst_max_usage"] = worst_usage;
  out["worst_max_abs_diff"] = worst_abs;
  out["worst_prob_sum_deviation"] = worst_prob_sum_dev;
  out["prob_sum_ok"] = sum_ok;
  out["pass"] = all_pass && sum_ok;
  std::ofstream(summary_) << out.dump(1) << std::endl;
  edm::LogPrint("UParTAK4v3protoModelClosure")
      << "V1 model closure: " << (all_pass && sum_ok ? "PASS" : "FAIL") << " (" << doc["cases"].size()
      << " cases, worst probability-sum deviation " << worst_prob_sum_dev << "), summary in " << summary_;
}

DEFINE_FWK_MODULE(UParTAK4v3protoModelClosure);
