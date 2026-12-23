// Untrusted uploaded image bytes: header dimension probes (PNG/JPEG/WebP/GIF/TIFF)
// and the Wuffs-based PNG decoder (with its OpenCV 16-bit fallback).
#include <cstddef>
#include <cstdint>

#include "turbo_ocr/decode/fast_png_decoder.h"
#include "turbo_ocr/decode/image_dims.h"

using namespace turbo_ocr::decode;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  (void)peek_image_dimensions(data, size);
  if (!FastPngDecoder::is_png(data, size)) return -1;
  (void)FastPngDecoder::decode(data, size);
  return 0;
}
