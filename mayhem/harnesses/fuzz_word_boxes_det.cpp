// Host post-processing of detector/recognizer output: DB box extraction from a probability map
// (detection/det_postprocess.cpp) and word placement inside a text line (recognition/word_boxes.cpp).
// Contracts: det_postprocess.h -- `bitmap` is the 8-bit binarisation of the CV_32F `pred_map` (same
// extent); word_boxes.h -- `img` is BGR/BGRA/gray and `line` is the box the recognizer read.
#include <fuzzer/FuzzedDataProvider.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <opencv2/core.hpp>

#include "turbo_ocr/detection/det_postprocess.h"
#include "turbo_ocr/recognition/word_boxes.h"

using namespace turbo_ocr;

// Line boxes are detector output, so they are made by the detector's own last step, region_to_box
// (det_postprocess.h): a fuzzed min-area rectangle is unclipped, ordered [tl, tr, br, bl], rounded and
// clamped to the page. Nothing else is assumed about their shape: a rectangle hanging over the page edge
// clamps to a non-parallelogram, and only the tl-tr and tl-bl edges are checked (>= 4 px) -- production
// passes such boxes to locate_words (ocr_pipeline_detail.h place_words, gpu_word_placer.cpp).
// Returns false when region_to_box rejects the rectangle (its own filter, as in production).
static bool consume_box(FuzzedDataProvider &fdp, int w, int h, Box &out) {
  const cv::RotatedRect rr(
      cv::Point2f(fdp.ConsumeFloatingPointInRange<float>(-0.5f * w, 1.5f * w),
                  fdp.ConsumeFloatingPointInRange<float>(-0.5f * h, 1.5f * h)),
      cv::Size2f(fdp.ConsumeFloatingPointInRange<float>(0.f, 2.f * w),
                 fdp.ConsumeFloatingPointInRange<float>(0.f, 2.f * h)),
      fdp.ConsumeFloatingPointInRange<float>(-90.f, 90.f));
  const float unclip = fdp.ConsumeFloatingPointInRange<float>(0.f, 3.f);
  const float min_side = fdp.ConsumeFloatingPointInRange<float>(0.f, 6.f);
  const auto box = detection::region_to_box(rr, unclip, min_side, 1.0f, 1.0f, w, h);
  if (!box) return false;
  out = *box;
  return true;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  if (fdp.ConsumeBool()) {
    // DB box extraction.
    const int h = fdp.ConsumeIntegralInRange<int>(1, 96), w = fdp.ConsumeIntegralInRange<int>(1, 96);
    cv::Mat pred(h, w, CV_32FC1), bitmap(h, w, CV_8UC1);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const float v = fdp.ConsumeIntegral<uint8_t>() / 255.0f;
        pred.at<float>(y, x) = v;
        bitmap.at<uint8_t>(y, x) = v > 0.3f ? 255 : 0;
      }
    const int oh = fdp.ConsumeIntegralInRange<int>(1, 4096), ow = fdp.ConsumeIntegralInRange<int>(1, 4096);
    const int rh = fdp.ConsumeIntegralInRange<int>(1, 4096), rw = fdp.ConsumeIntegralInRange<int>(1, 4096);
    const float thr = fdp.ConsumeProbability<float>(), unclip = fdp.ConsumeFloatingPointInRange<float>(0.f, 4.f);
    const float min_side = fdp.ConsumeFloatingPointInRange<float>(0.f, 8.f);
    const float min_unclipped = fdp.ConsumeFloatingPointInRange<float>(0.f, 16.f);
    std::vector<cv::Point> shifted;
    cv::Mat mask;
    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hier;
    (void)detection::extract_boxes_from_bitmap(pred, bitmap, oh, ow, rh, rw, thr, unclip, min_side,
                                               min_unclipped, shifted, mask, contours, hier);
    float xs[4], ys[4];
    for (int i = 0; i < 4; ++i) { xs[i] = fdp.ConsumeFloatingPoint<float>(); ys[i] = fdp.ConsumeFloatingPoint<float>(); }
    detection::order_quad_tl_tr_br_bl(xs, ys);
    return 0;
  }
  // Word placement.
  const int h = fdp.ConsumeIntegralInRange<int>(9, 64), w = fdp.ConsumeIntegralInRange<int>(9, 128);
  static const int kTypes[] = {CV_8UC1, CV_8UC3, CV_8UC4};
  cv::Mat img(h, w, kTypes[fdp.ConsumeIntegralInRange<int>(0, 2)]);
  for (int y = 0; y < h; ++y) {
    uint8_t *row = img.ptr<uint8_t>(y);
    for (size_t i = 0; i < static_cast<size_t>(w) * img.elemSize(); ++i) row[i] = fdp.ConsumeIntegral<uint8_t>();
  }
  Box line;
  if (!consume_box(fdp, w, h, line)) return -1;
  std::vector<recognition::CtcWord> words(fdp.ConsumeIntegralInRange<int>(0, 8));
  for (auto &cw : words) {
    cw.text = fdp.ConsumeRandomLengthString(6);
    cw.score = fdp.ConsumeProbability<float>();
    cw.first = fdp.ConsumeFloatingPointInRange<float>(-0.5f, 1.5f);
    cw.last = fdp.ConsumeFloatingPointInRange<float>(-0.5f, 1.5f);
  }
  std::vector<Box> lines;
  for (int n = fdp.ConsumeIntegralInRange<int>(0, 4); n > 0; --n) {
    Box b;
    if (consume_box(fdp, w, h, b)) lines.push_back(b);
  }
  (void)recognition::locate_words(img, line, words, lines);
  return 0;
}
