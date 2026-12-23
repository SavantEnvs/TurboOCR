// Declarative query-parameter validation (commit 6cbf0578): the input is a query string
// "k=v&k2=v2", validated against several endpoint specs, strict and lenient.
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "turbo_ocr/validation/request_validation.h"

using namespace turbo_ocr::server;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::map<std::string, std::string> params;
  std::string cur(reinterpret_cast<const char *>(data), size);
  size_t pos = 0;
  while (pos <= cur.size()) {
    size_t amp = cur.find('&', pos);
    if (amp == std::string::npos) amp = cur.size();
    std::string kv = cur.substr(pos, amp - pos);
    size_t eq = kv.find('=');
    if (eq == std::string::npos) params[kv] = "";
    else params[kv.substr(0, eq)] = kv.substr(eq + 1);
    pos = amp + 1;
  }
  for (auto &kv : params) (void)is_known_param(kv.first);

  EndpointSpec specs[4];
  specs[1].pixel_dims = true;
  specs[1].routing = RoutingSupport::kSupported;
  specs[2].pdf_options = true;
  specs[2].markdown_embed = true;
  specs[2].ocr_options = false;
  specs[3].routing = RoutingSupport::kSupported;
  specs[3].layout_only_allowed = false;
  const std::set<std::string> vt = {"default", "vlm"}, vf = {"default", "latexvlm"};
  for (auto &spec : specs)
    for (bool strict : {false, true}) {
      turbo_ocr::backend_routing::RequestRouting rr;
      std::vector<std::string> ignored;
      (void)validate_params(params, spec, vt, vf, strict, &rr, &ignored);
    }
  return 0;
}
