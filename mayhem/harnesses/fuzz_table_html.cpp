// Untrusted VLM table output: HTML sanitizer and OTSL -> HTML converter.
#include <cstddef>
#include <cstdint>
#include <string>

#include "turbo_ocr/table/html_reconstruct.h"

namespace turbo_ocr::table {
std::string otsl_to_html(const std::string &otsl);  // src/table/vlm/otsl_html.cpp
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  (void)turbo_ocr::table::sanitize_table_html(s);
  (void)turbo_ocr::table::otsl_to_html(s);
  return 0;
}
