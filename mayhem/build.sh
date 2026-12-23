#!/usr/bin/env bash
#
# mayhem/build.sh — build the TurboOCR host-side fuzz harnesses and the unit-test oracle.
# Only the CPU-only parsers/post-processors are built (no CUDA/TensorRT/ORT/Drogon): each is compiled
# straight from upstream's sources, sanitized, with SanCov (fuzzer-no-link) on the project objects.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
INC="-I$SRC/include -I$SRC/third_party -I$SRC/third_party/simdutf"
CV_INC="-I/usr/include/opencv4"
CV_LIBS="-lopencv_imgcodecs -lopencv_imgproc -lopencv_core"
B="$SRC/build-mayhem"       # gitignored by upstream's /build-*/ (item 16)
T="$SRC/build-tests"
mkdir -p "$B" "$T"

# ---- 1) sanitized project objects (the fuzzed code) -------------------------------------------
FZ="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -O1 -std=c++20"
compile() {  # compile <flags> <src> <obj>
  $CXX $1 $INC -c "$2" -o "$3"
}
pids=()
compile "$FZ"                          src/backend_routing/routing_config.cpp "$B/routing_config.o" & pids+=($!)
compile "$FZ"                          src/table/html_reconstruct.cpp         "$B/html_reconstruct.o" & pids+=($!)
compile "$FZ -I$SRC/mayhem/stubs"      src/table/vlm/otsl_html.cpp            "$B/otsl_html.o" & pids+=($!)
compile "$FZ"                          src/formula/latex_extract.cpp          "$B/latex_extract.o" & pids+=($!)
compile "$FZ $CV_INC"                  src/decode/fast_png_decoder.cpp        "$B/fast_png_decoder.o" & pids+=($!)
compile "$FZ -march=x86-64-v3"         src/recognition/ctc_decode.cpp         "$B/ctc_decode.o" & pids+=($!)
compile "$FZ $CV_INC -I$SRC/src/pdf/render" src/pdf/render/pdf_ppm.cpp        "$B/pdf_ppm.o" & pids+=($!)
compile "$FZ"                          src/formula/ppformulanet/formula_tokenizer.cpp "$B/formula_tokenizer.o" & pids+=($!)
compile "$FZ"                          src/formula/ppformulanet/latex_normalize.cpp   "$B/latex_normalize.o" & pids+=($!)
compile "$FZ"                          src/docassembly/repetition_guard.cpp   "$B/repetition_guard.o" & pids+=($!)
compile "$FZ"                          src/docassembly/table_merge.cpp        "$B/table_merge.o" & pids+=($!)
compile "$FZ"                          src/docassembly/title_level.cpp        "$B/title_level.o" & pids+=($!)
compile "$FZ $CV_INC"                  src/recognition/word_boxes.cpp         "$B/word_boxes.o" & pids+=($!)
compile "$FZ $CV_INC"                  src/detection/det_postprocess.cpp      "$B/det_postprocess.o" & pids+=($!)
compile "$FZ"                          src/table/slanext/slanext_dict.cpp     "$B/slanext_dict.o" & pids+=($!)
compile "$FZ"                          src/markdown/markdown_export.cpp       "$B/markdown_export.o" & pids+=($!)
compile "$FZ"                          src/markdown/markdown_columns.cpp      "$B/markdown_columns.o" & pids+=($!)
compile "$FZ"                          src/markdown/markdown_latex.cpp        "$B/markdown_latex.o" & pids+=($!)
PDFIUM="-I$SRC/third_party/pdfium/include"
compile "$FZ $PDFIUM -I$SRC/src/pdf/text"   src/pdf/text/pdf_text_layer.cpp    "$B/pdf_text_layer.o" & pids+=($!)
compile "$FZ $PDFIUM -I$SRC/src/pdf/text"   src/pdf/text/pdf_text_extract.cpp  "$B/pdf_text_extract.o" & pids+=($!)
compile "$FZ $PDFIUM -I$SRC/src/pdf/text"   src/pdf/text/pdf_text_verify.cpp   "$B/pdf_text_verify.o" & pids+=($!)
for p in "${pids[@]}"; do wait "$p"; done
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
$CC  $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

# ---- 2) harnesses: fuzzer + standalone reproducer ----------------------------------------------
build_harness() {  # build_harness <name> <extra objs> <extra compile flags> <extra libs>
  local n="$1" objs="$2" cflags="$3" libs="$4"
  $CXX $FZ $INC $cflags -c "mayhem/harnesses/$n.cpp" -o "$B/$n.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/$n.o" $objs "$B/lsan_off.o" $libs -o "/mayhem/$n"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/$n.o" $objs "$B/lsan_off.o" "$B/standalone_main.o" $libs -o "/mayhem/$n-standalone"
}
build_harness fuzz_json_image_field   ""                                              "" ""
build_harness fuzz_table_html         "$B/html_reconstruct.o $B/otsl_html.o"          "" ""
build_harness fuzz_latex_extract      "$B/latex_extract.o"                            "" ""
build_harness fuzz_routing_inline     "$B/routing_config.o"                           "" ""
build_harness fuzz_request_validation "$B/routing_config.o"                           "" ""
build_harness fuzz_ctc_decode         "$B/ctc_decode.o"                               "" ""
build_harness fuzz_ppm_decode         "$B/pdf_ppm.o"                                  "$CV_INC -I$SRC/src/pdf/render" "$CV_LIBS"
build_harness fuzz_formula_tokenizer  "$B/formula_tokenizer.o $B/latex_normalize.o"   "" ""
build_harness fuzz_docassembly        "$B/repetition_guard.o $B/table_merge.o $B/title_level.o" "" ""
build_harness fuzz_word_boxes_det     "$B/word_boxes.o $B/det_postprocess.o"          "$CV_INC" "$CV_LIBS"
build_harness fuzz_slanext_dict       "$B/slanext_dict.o"                             "" ""
build_harness fuzz_markdown_export    "$B/markdown_export.o $B/markdown_columns.o $B/markdown_latex.o $B/html_reconstruct.o" "" ""
# libpdfium.so: upstream's vendored x86-64 SDK, tracked in the repo (third_party/pdfium, pinned bblanchon
# chromium/7857), so it needs no download and the build stays offline. It stays uninstrumented.
PDFIUM_LIB="-L$SRC/third_party/pdfium/lib -lpdfium -Wl,-rpath,$SRC/third_party/pdfium/lib"
build_harness fuzz_pdf_text           "$B/pdf_text_layer.o $B/pdf_text_extract.o $B/pdf_text_verify.o" "$PDFIUM" "$PDFIUM_LIB"
build_harness fuzz_image_decode       "$B/fast_png_decoder.o"                         "$CV_INC" "$CV_LIBS"

# ---- 3) the project's own Catch2 unit tests, NORMAL flags (no sanitizers), for test.sh ----------
# This is upstream's `turbo_ocr_tests` target (CMakeLists.txt, the add_executable list) built the way its
# CPU-only configuration builds it: every test file in that list, plus the sources the CPU library and
# turbo_ocr_common provide for them. Upstream's CMake itself is not run (it needs ONNX Runtime, which is
# fetched from the network, and CUDA/Drogon for the servers); the list below is its list.
# Real exclusions, none of them a CPU-buildable test of the code under test:
#   - src/formula/ppformulanet/{ort_session,cpu_formula_recognizer}, src/engine, src/*/cpu_paddle_*,
#     cpu_ocr_pipeline, cpu_slanext_table, cpu_doc_orientation, cpu_paddle_layout: need ONNX Runtime
#     (not in the image, downloaded by upstream's CMake). No test in turbo_ocr_tests references them.
#   - src/formula/ppformulanet/ppformulanet_preprocess.cpp needs opencv calib3d (only core/imgcodecs/imgproc
#     are installed); src/pdf/page_image_encoder.cpp needs libturbojpeg. Not referenced by the test list.
#   - tests/recognition/test_word_boxes_gpu.cpp, tests/lang_cls/test_script_id.cpp and
#     tests/pipeline/test_multi_rec.cpp need CUDA (cudaGetDeviceCount / cudaError_t); upstream does not
#     register them in turbo_ocr_tests either.
#   - tests/{formula/test_formula_preprocess,formula/test_formulanet_ar_loop,pipeline/test_finalize_deferred,
#     router/test_cua_router,table/test_otsl_to_html,vlm/test_openai_parsers}.cpp are not in upstream's
#     turbo_ocr_tests list (GPU/ORT/Drogon-side suites), so they are not run here either.
TF="-O1 -march=x86-64-v3 -std=c++20 -DUSE_CPU_ONLY -DTURBO_CPU_ONLY $COVERAGE_FLAGS $INC -I$SRC/third_party/catch2 -I$SRC/third_party/cli11 $CV_INC $PDFIUM -I$SRC/src/pdf/render -I$SRC/src/pdf/text"
tsrc=(tests/common/test_box.cpp tests/common/test_cjk_stats.cpp tests/common/test_encoding.cpp
      tests/common/test_serialization.cpp tests/server/test_language_paths.cpp
      tests/pdf/test_pdf_renderer_liveness.cpp tests/recognition/test_ctc_decode.cpp
      tests/recognition/test_word_boxes.cpp tests/common/test_perspective.cpp
      tests/detection/test_det_postprocess.cpp tests/decode/test_image_dims.cpp tests/layout/test_xy_cut.cpp
      tests/layout/test_reading_order_buckets.cpp tests/layout/test_layout_blocks.cpp
      tests/layout/test_blocks_aggregate.cpp tests/common/test_logger_ratelimit.cpp
      tests/server/test_server_config.cpp tests/docassembly/test_docassembly.cpp
      tests/server/test_dict_resolution.cpp tests/pipeline/test_gpu_safety.cpp
      tests/backend_routing/test_routing_config.cpp tests/recognition/test_rec_geometry.cpp
      tests/validation/test_request_validation.cpp tests/server/test_pool_sizing.cpp
      tests/server/test_host_allocator.cpp tests/common/test_env_utils.cpp tests/common/test_elf_machine.cpp
      tests/table/test_html_reconstruct.cpp tests/formula/test_formula_tokenizer.cpp
      tests/decode/test_png_guards.cpp tests/decode/test_jpeg_codec.cpp tests/decode/test_json_image_field.cpp
      tests/decode/test_host_image_pool.cpp tests/pipeline/test_pipeline_detail.cpp
      tests/pdf/test_pdf_mode_strict.cpp tests/common/test_serialization_escape.cpp
      tests/common/test_logger_bounds.cpp tests/formula/test_latex_extract.cpp
      tests/formula/test_latex_normalize.cpp tests/table/test_cell_matcher.cpp tests/table/test_slanext_dict.cpp
      tests/table/test_slanext_postprocess.cpp tests/table/test_slanext_postprocess_aabb.cpp
      tests/sanitizer_setup.cpp third_party/catch2/catch_amalgamated.cpp
      # sources under test (turbo_ocr_common + the CPU-library TUs the tests resolve against)
      src/detection/det_postprocess.cpp src/common/cjk_stats.cpp src/formula/latex_extract.cpp
      src/recognition/ctc_decode.cpp src/recognition/word_boxes.cpp src/decode/fast_png_decoder.cpp
      src/decode/host_image_pool.cpp src/layout/order/reading_order.cpp src/layout/order/xy_cut.cpp
      src/layout/blocks/match_unsorted.cpp src/layout/blocks/child_blocks.cpp
      src/layout/blocks/text_line_cluster.cpp src/docassembly/repetition_guard.cpp
      src/docassembly/title_level.cpp src/docassembly/table_merge.cpp src/backend_routing/routing_config.cpp
      src/markdown/markdown_export.cpp src/markdown/markdown_latex.cpp src/markdown/markdown_columns.cpp
      src/markdown/markdown_assets.cpp third_party/simdutf/simdutf.cpp
      src/server/server_config.cpp src/server/host_allocator.cpp
      src/pdf/render/pdf_renderer.cpp src/pdf/render/pdf_ppm.cpp src/pdf/render/pdf_daemon.cpp
      src/pdf/text/pdf_text_layer.cpp src/pdf/text/pdf_text_extract.cpp src/pdf/text/pdf_text_verify.cpp
      src/formula/ppformulanet/formula_tokenizer.cpp src/formula/ppformulanet/latex_normalize.cpp
      src/table/slanext/slanext_host_decode.cpp src/table/slanext/slanext_postprocess.cpp
      src/table/slanext/slanext_dict.cpp src/table/cell_matcher.cpp src/table/html_reconstruct.cpp
      src/table/vlm/otsl_html.cpp)
# per-file flags upstream's CMake sets: word_boxes without FMA contraction, slanext_host_decode fast-math;
# otsl_html needs the cuda_runtime.h stub (see above).
extra_flags() {
  case "$1" in
    src/recognition/word_boxes.cpp)            echo "-ffp-contract=off" ;;
    src/table/slanext/slanext_host_decode.cpp) echo "-ffast-math -fopenmp-simd" ;;
    src/table/vlm/otsl_html.cpp)               echo "-I$SRC/mayhem/stubs" ;;
  esac
}
if [ ! -x "$T/turbo_ocr_unit_tests" ]; then
  objs=(); tp=()
  for f in "${tsrc[@]}"; do
    o="$T/$(echo "$f" | tr '/' '_').o"
    $CXX $TF $(extra_flags "$f") -c "$f" -o "$o" & tp+=($!)
    objs+=("$o")
    while [ "$(jobs -rp | wc -l)" -ge "$MAYHEM_JOBS" ]; do sleep 0.2; done
  done
  for p in "${tp[@]}"; do wait "$p"; done
  $CXX "${objs[@]}" $CV_LIBS $PDFIUM_LIB -ldl -lpthread -o "$T/turbo_ocr_unit_tests"
fi
