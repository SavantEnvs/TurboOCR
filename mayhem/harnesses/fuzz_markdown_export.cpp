// Markdown export of a parsed page: render_markdown over an OcrPipelineResult whose text items, layout
// boxes, table HTML and formula LaTeX come from the (untrusted) VLM / layout output.
#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "turbo_ocr/layout/layout_types.h"
#include "turbo_ocr/markdown/markdown_export.h"
#include "turbo_ocr/pipeline/pipeline_result.h"

using namespace turbo_ocr;

static Box consume_box(FuzzedDataProvider &fdp) {
  Box b;
  for (auto &p : b.pts) { p[0] = fdp.ConsumeIntegralInRange<int>(-50, 1200); p[1] = fdp.ConsumeIntegralInRange<int>(-50, 1200); }
  return b;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  pipeline::OcrPipelineResult res;
  const int nl = fdp.ConsumeIntegralInRange<int>(0, 12);
  for (int i = 0; i < nl; ++i) {
    layout::LayoutBox lb;
    lb.class_id = fdp.ConsumeIntegralInRange<int>(-1, static_cast<int>(layout::kLayoutLabels.size()));
    lb.score = fdp.ConsumeProbability<float>();
    lb.box = consume_box(fdp);
    lb.id = fdp.ConsumeBool() ? i : fdp.ConsumeIntegralInRange<int>(-1, 15);
    res.layout.push_back(lb);
  }
  const int nr = fdp.ConsumeIntegralInRange<int>(0, 12);
  for (int i = 0; i < nr; ++i) {
    OCRResultItem it;
    it.text = fdp.ConsumeRandomLengthString(64);
    it.confidence = fdp.ConsumeProbability<float>();
    it.box = consume_box(fdp);
    it.id = i;
    it.layout_id = fdp.ConsumeIntegralInRange<int>(-1, 15);
    res.results.push_back(std::move(it));
  }
  const int nt = fdp.ConsumeIntegralInRange<int>(0, 3);
  for (int i = 0; i < nt; ++i) {
    router::TableResult t;
    t.layout_id = fdp.ConsumeIntegralInRange<int>(-1, 15);
    t.html = fdp.ConsumeRandomLengthString(256);
    t.box = consume_box(fdp);
    res.tables.push_back(std::move(t));
  }
  const int nf = fdp.ConsumeIntegralInRange<int>(0, 3);
  for (int i = 0; i < nf; ++i) {
    router::FormulaResult f;
    f.layout_id = fdp.ConsumeIntegralInRange<int>(-1, 15);
    f.latex = fdp.ConsumeRandomLengthString(256);
    f.box = consume_box(fdp);
    res.formulas.push_back(std::move(f));
  }
  for (int i = 0; i < nl; ++i) res.reading_order.push_back(fdp.ConsumeIntegralInRange<int>(-1, nl));
  res.image_cols = fdp.ConsumeIntegralInRange<int>(0, 2000);
  res.image_rows = fdp.ConsumeIntegralInRange<int>(0, 2000);

  markdown::MarkdownOptions opts;
  opts.fold_formula_numbers = fdp.ConsumeBool();
  opts.min_text_codepoints = fdp.ConsumeIntegralInRange<int>(0, 4);
  opts.safe_formula_fallback = fdp.ConsumeBool();
  opts.drop_collapsed_formulas = fdp.ConsumeBool();
  opts.column_aware_order = fdp.ConsumeBool();
  std::vector<markdown::MarkdownAsset> assets;
  (void)markdown::render_markdown(res, opts, &assets);
  return 0;
}
