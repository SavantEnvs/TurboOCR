// FormulaTokenizer::load parses a HuggingFace tokenizer.json (model asset file) with nlohmann::json;
// decode() and latex_post_process() then run over the loaded vocab.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <unistd.h>

#include "turbo_ocr/formula/ppformulanet/formula_tokenizer.h"

using turbo_ocr::formula::FormulaTokenizer;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const char *dir = std::getenv("TMPDIR");
  std::string path = std::string(dir && *dir ? dir : "/tmp") + "/fuzz_tok_XXXXXX";
  int fd = ::mkstemp(path.data());
  if (fd < 0) return 0;
  size_t off = 0;
  while (off < size) {
    ssize_t n = ::write(fd, data + off, size - off);
    if (n <= 0) break;
    off += static_cast<size_t>(n);
  }
  ::close(fd);
  auto tok = FormulaTokenizer::load(path);
  ::unlink(path.c_str());
  if (tok) {
    std::vector<int64_t> ids;
    const int64_t n = static_cast<int64_t>(tok->vocab_size());
    for (int64_t i = -2; i < n + 2 && i < 64; ++i) ids.push_back(i);
    (void)tok->decode(ids, false);
    (void)tok->decode(ids, true);
    ids.assign(1, tok->eos_id());
    (void)tok->decode(ids, true);
  }
  (void)FormulaTokenizer::latex_post_process(
      std::string(reinterpret_cast<const char *>(data), size));
  return 0;
}
