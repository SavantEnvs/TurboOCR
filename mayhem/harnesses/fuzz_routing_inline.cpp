// Per-request inline backend JSON (route_table / route_formula) and parser names.
#include <cstddef>
#include <cstdint>
#include <string>

#include "turbo_ocr/backend_routing/routing_config.h"

using namespace turbo_ocr::backend_routing;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return -1;
  // First byte picks the modality; the rest is the JSON text.
  static const char *kMod[] = {"text", "table", "formula"};
  const std::string modality = kMod[data[0] % 3];
  std::string json(reinterpret_cast<const char *>(data) + 1, size - 1);
  try {
    (void)parse_inline_backend(modality, json);  // documented to throw RoutingConfigError
  } catch (const RoutingConfigError &) {
  }
  Parser p;
  (void)parse_parser(json, p);
  return 0;
}
