// LaTeX extraction from untrusted model/VLM replies.
#include <cstddef>
#include <cstdint>
#include <string>

#include "turbo_ocr/formula/latex_extract.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  (void)turbo_ocr::formula::extract_latex(s);
  return 0;
}
