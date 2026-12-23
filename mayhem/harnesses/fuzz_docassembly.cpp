// Document-assembly passes over parsed blocks (labels, bbox and content come from VLM/layout output):
// cross-page table merge, title levels, repetition guard, full-width -> half-width.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <fuzzer/FuzzedDataProvider.h>

#include "turbo_ocr/docassembly/parsing_block.h"
#include "turbo_ocr/docassembly/repetition_guard.h"
#include "turbo_ocr/docassembly/table_merge.h"
#include "turbo_ocr/docassembly/title_level.h"

using namespace turbo_ocr::docassembly;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  static const char *kLabels[] = {"table", "paragraph_title", "doc_title", "text", "table_title", "figure"};
  std::vector<std::vector<ParsingBlock>> pages(fdp.ConsumeIntegralInRange<int>(1, 4));
  int id = 0;
  for (auto &page : pages) {
    int nb = fdp.ConsumeIntegralInRange<int>(0, 6);
    for (int i = 0; i < nb && fdp.remaining_bytes(); ++i) {
      ParsingBlock b;
      b.label = kLabels[fdp.ConsumeIntegralInRange<int>(0, 5)];
      for (auto &v : b.bbox) v = fdp.ConsumeIntegralInRange<int>(-100, 2000);
      b.content = fdp.ConsumeRandomLengthString(512);
      b.global_block_id = id++;
      b.page_index = static_cast<int>(&page - pages.data());
      page.push_back(std::move(b));
    }
  }
  std::string tail = fdp.ConsumeRemainingBytesAsString();
  merge_tables_across_pages(pages);
  assign_title_levels(pages);
  (void)get_symbol_and_level(tail);
  (void)full_to_half(tail);
  (void)truncate_repetitive_content(tail);
  (void)truncate_repetitive_content(tail, 2, 2, 2, 5);
  return 0;
}
