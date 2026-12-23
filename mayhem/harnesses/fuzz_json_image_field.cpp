// Request-body scanner for {"image": "<base64>", ...} (HTTP /ocr route).
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "turbo_ocr/decode/json_image_field.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string_view body(reinterpret_cast<const char *>(data), size);
  auto r = turbo_ocr::decode::find_json_image_field(body);
  if (r) {
    // The returned span must lie inside the input buffer.
    const char *b = body.data();
    if (!(r->base64.data() >= b && r->base64.data() + r->base64.size() <= b + body.size())) __builtin_trap();
  }
  return 0;
}
