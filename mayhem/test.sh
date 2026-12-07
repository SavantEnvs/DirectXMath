#!/usr/bin/env bash
#
# mayhem/test.sh — RUN upstream's test suite (directxmathtest) and the known-answer self-test, both
# built by mayhem/build.sh.
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# 1) Upstream's suite (walbourn/directxmathtest), built by build.sh in out/tests: run it with ctest and
#    map each ctest test (math3, stack, shmath, xdsp and the Extensions testers) to CTRF via ctest's JUnit.
# 2) The known-answer self-test out/dxm_selftest (an extra): every CHECK prints PASS/FAIL.
TESTDIR="$SRC/out/tests"
RUNNER="$SRC/out/dxm_selftest"
if [ ! -f "$TESTDIR/CTestTestfile.cmake" ] || [ ! -x "$TESTDIR/bin/math3" ] || [ ! -x "$RUNNER" ]; then
  echo "missing $TESTDIR (ctest tree / bin/math3) or $RUNNER — mayhem/build.sh should have built them" >&2
  emit_ctrf "cmake-ctest" 0 1 0
  exit 1
fi

junit="$TESTDIR/ctest-junit.xml"
rm -f "$junit"
(cd "$TESTDIR" && ctest --output-on-failure --output-junit "$junit"); crc=$?
attr() { sed -n "s/.*<testsuite[^>]*[[:space:]]$1=\"\([0-9]*\)\".*/\1/p;" "$junit" 2>/dev/null | head -n1; }
# The <testsuite ...> start tag spans several lines; flatten it first.
if [ -f "$junit" ]; then tr '\n\t' '  ' <"$junit" >"$junit.flat" && mv "$junit.flat" "$junit"; fi
c_tests=$(attr tests); c_fail=$(attr failures); c_dis=$(attr disabled); c_skip=$(attr skipped)
c_tests=${c_tests:-0}; c_fail=${c_fail:-0}; c_dis=${c_dis:-0}; c_skip=${c_skip:-0}
c_skip=$(( c_skip + c_dis ))
c_pass=$(( c_tests - c_fail - c_skip )); [ "$c_pass" -ge 0 ] || c_pass=0
# ctest exiting non-zero with no failure recorded, or no tests at all, is a failure too.
if [ "$crc" -ne 0 ] && [ "$c_fail" -eq 0 ]; then c_fail=1; fi
if [ "$c_tests" -eq 0 ]; then c_fail=$(( c_fail + 1 )); fi
echo "ctest: tests=$c_tests passed=$c_pass failed=$c_fail skipped=$c_skip (exit $crc)"

log=$("$RUNNER" 2>&1); rc=$?
echo "$log"
s_pass=$(grep -c '^PASS ' <<<"$log" || true)
s_fail=$(grep -c '^FAIL ' <<<"$log" || true)
if [ "$rc" -ne 0 ] && [ "$s_fail" -eq 0 ]; then s_fail=1; fi
if [ "$s_pass" -eq 0 ] && [ "$s_fail" -eq 0 ]; then s_fail=1; fi

emit_ctrf "cmake-ctest" $(( c_pass + s_pass )) $(( c_fail + s_fail )) "$c_skip"
