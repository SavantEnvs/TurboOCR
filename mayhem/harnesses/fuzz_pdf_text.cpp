// PDF text-layer extraction (src/pdf/text/*): the bytes are a PDF handed to PdfDocument exactly as the
// /ocr/pdf routes do (pdf_request.cpp, pdf_job.cpp). PDFium itself (vendored libpdfium.so) is a prebuilt
// binary and stays uninstrumented; the project's own code that walks its handles is sanitized: the page
// cache, rotation transforms, UTF-16 -> UTF-8, line/word/char grouping, the auto_verified sanity check and
// the word re-boxing. State kept across inputs, on purpose: PDFium's one-time library init (ensure_pdfium_initialized);
// every PdfDocument and its page handles are per input.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "turbo_ocr/common/types.h"
#include "turbo_ocr/pdf/pdf_text_layer.h"

using namespace turbo_ocr;

// The line bounds are floats read out of PDFium and can be NaN, inf or huge on a hostile PDF; a plain
// float->int cast of those is UB in the harness. Saturate into +-1e6 (NaN -> 0) before building the pixel box.
static int sat_px(float v) {
  if (!(v == v)) return 0;
  return static_cast<int>(std::min(1e6f, std::max(-1e6f, v)));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  pdf::PdfDocument doc(data, size);
  if (!doc.ok()) return -1;  // not a loadable PDF: PDFium's own verdict
  const int pages = std::min(doc.page_count(), 4);
  for (int p = 0; p < pages; ++p) {
    const pdf::PdfPageText pt = doc.extract_page(p);
    (void)doc.text_in_rect_pt(p, 0.f, 0.f, pt.page_width_pt, pt.page_height_pt);
    // One OCR result per text line, boxed in pixels at 72 dpi (= points) so the text layer is looked up
    // inside each box (mode=auto_verified).
    std::vector<OCRResultItem> results;
    for (const auto &ln : pt.lines) {
      OCRResultItem it;
      it.text = ln.text;
      const int x0 = sat_px(ln.x0_pt), y0 = sat_px(ln.y0_pt);
      const int x1 = sat_px(ln.x1_pt), y1 = sat_px(ln.y1_pt);
      it.box[0] = {x0, y0};
      it.box[1] = {x1, y0};
      it.box[2] = {x1, y1};
      it.box[3] = {x0, y1};
      for (const auto &w : ln.words) {
        OCRWord ow;
        ow.text = w.text;
        it.words.push_back(std::move(ow));
      }
      results.push_back(std::move(it));
      if (results.size() >= 64) break;
    }
    pdf::verify_results_with_text_layer(results, doc, p, 72, &pt);
    // Same, at a non-trivial dpi.
    pdf::verify_results_with_text_layer(results, doc, p, 150, &pt);
  }
  return 0;
}
