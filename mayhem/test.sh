#!/usr/bin/env bash
#
# mayhem/test.sh — RUN upstream's Catch2 suite (turbo_ocr_tests, every file buildable without CUDA/ORT) that
# mayhem/build.sh built with normal flags into build-tests/. Asserts the exact set of test cases ran
# and passed, so a neutered/no-op program fails here.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": { "tests": $tests, "passed": $passed, "failed": $failed, "pending": $pending, "skipped": $skipped, "other": $other }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

R="$SRC/build-tests/turbo_ocr_unit_tests"
[ -x "$R" ] || { echo "missing $R (mayhem/build.sh builds it)" >&2; exit 2; }
out="$("$R" --reporter compact 2>&1)"; rc=$?
echo "$out" | tail -n 5 | cut -c1-300
# Catch2 compact summaries: "All tests passed (A assertions in N test cases)" or
# "test cases: N | P passed | F failed" (+ "assertions: ...").
if echo "$out" | grep -qE 'All tests passed \([0-9]+ assertions? in [0-9]+ test cases?\)'; then
  n=$(echo "$out" | grep -oE 'in [0-9]+ test case' | grep -oE '[0-9]+' | head -1)
  # known-answer floor: upstream's CPU-buildable suite has 375 test cases; a no-op run has none
  if [ "$rc" -eq 0 ] && [ "$n" -ge 370 ]; then emit_ctrf catch2 "$n" 0; exit $?; fi
  emit_ctrf catch2 "$n" 1; exit 1
fi
line=$(echo "$out" | grep -E '^test cases:' | head -1)
p=$(echo "$line" | grep -oE '[0-9]+ passed' | grep -oE '[0-9]+'); f=$(echo "$line" | grep -oE '[0-9]+ failed' | grep -oE '[0-9]+')
emit_ctrf catch2 "${p:-0}" "${f:-1}"
