// CTC post-processing of recognizer output: greedy decode, argmax, and word splitting.
// Contract (ctc_decode.h): `logits` is [seq_len, num_classes] and num_classes is the
// label-list size (class i <-> label_list[i], blank at 0).
#include <fuzzer/FuzzedDataProvider.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "turbo_ocr/recognition/ctc_decode.h"

using namespace turbo_ocr::recognition;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const int num_classes = fdp.ConsumeIntegralInRange<int>(1, 48);
  const int seq_len = fdp.ConsumeIntegralInRange<int>(0, 96);
  std::vector<std::string> labels;
  labels.emplace_back("");  // CTC blank
  for (int i = 1; i < num_classes; ++i) labels.push_back(fdp.ConsumeRandomLengthString(4));
  std::vector<float> logits(static_cast<size_t>(seq_len) * num_classes);
  for (auto &f : logits) f = fdp.ConsumeFloatingPoint<float>();
  const int input_w = fdp.ConsumeIntegralInRange<int>(1, 4096);
  const int content_w = fdp.ConsumeIntegralInRange<int>(1, input_w);

  (void)ctc_greedy_decode_raw(logits.data(), seq_len, num_classes, labels);
  std::vector<int> idx(seq_len > 0 ? seq_len : 1);
  std::vector<float> sc(seq_len > 0 ? seq_len : 1);
  ctc_argmax(logits.data(), seq_len, num_classes, idx.data(), sc.data());
  (void)ctc_greedy_decode(idx.data(), sc.data(), seq_len, labels);
  (void)ctc_greedy_decode_words(idx.data(), sc.data(), seq_len, input_w, content_w, labels);
  return 0;
}
