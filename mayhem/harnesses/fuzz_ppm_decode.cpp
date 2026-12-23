// PPM (P5/P6) page raster parse+decode: the pdf renderer hands rendered pages over as PPM files.
// decode_ppm(path) mmaps the file, parses the header and converts to BGR; ppm_is_complete()
// is the streamed safety-net's header probe. Both take the file path, so the input goes to a temp file.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <unistd.h>

#include "turbo_ocr/pdf/render/pdf_renderer.h"
#include "pdf_renderer_internal.h"  // src/pdf/render (added with -I)

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const char *dir = std::getenv("TMPDIR");
  std::string path = std::string(dir && *dir ? dir : "/tmp") + "/fuzz_ppm_XXXXXX";
  int fd = ::mkstemp(path.data());
  if (fd < 0) return 0;
  size_t off = 0;
  while (off < size) {
    ssize_t n = ::write(fd, data + off, size - off);
    if (n <= 0) break;
    off += static_cast<size_t>(n);
  }
  ::close(fd);
  (void)turbo_ocr::render::pdfrdetail::ppm_is_complete(path);
  (void)turbo_ocr::render::PdfRenderer::decode_ppm(path);  // unlinks the file
  ::unlink(path.c_str());
  return 0;
}
