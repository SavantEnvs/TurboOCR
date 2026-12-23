// SLANeXt table-structure dictionary: CharDict::from_text on the bytes, and CharDict::from_path on a
// temp file (the loader takes a path; $TURBO_OCR_TABLE_DICT_PATH feeds it in the server).
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unistd.h>

#include "turbo_ocr/table/slanext/slanext_dict.h"

using namespace turbo_ocr::table;

static void walk(const CharDict &d) {
  for (std::size_t i = 0; i <= d.len(); ++i) { (void)d.token(i); (void)d.is_td_token(i); }
  (void)d.empty();
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  walk(CharDict::from_text(std::string_view(reinterpret_cast<const char *>(data), size)));

  const char *td = getenv("TMPDIR");
  std::string path = std::string(td && *td ? td : "/tmp") + "/slanext_dict_XXXXXX";
  int fd = mkstemp(path.data());
  if (fd < 0) return 0;
  size_t off = 0;
  while (off < size) {
    ssize_t n = write(fd, data + off, size - off);
    if (n <= 0) break;
    off += static_cast<size_t>(n);
  }
  close(fd);
  walk(CharDict::from_path(path));
  unlink(path.c_str());
  return 0;
}
