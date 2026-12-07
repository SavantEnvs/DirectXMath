#!/usr/bin/env bash
#
# mayhem/build.sh — build the DirectXMath fuzz harnesses, upstream's test suite and the known-answer self-test.
#
# DirectXMath is header-only (Inc/, XDSP/) plus one translation unit, SHMath/DirectXSH.cpp, so there is
# no upstream build step beyond compiling that file; the headers are instrumented through the harnesses
# that include them. Non-Windows builds need the SAL annotation header sal.h (upstream README); the
# Dockerfile caches a pinned copy under /opt/toolchains/deps/sal-*/include, so this script runs offline.
# Outputs go to out/ (gitignored upstream as /out), so `git clean -ffdX` resets them.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
# SanCov for the fuzzed code. DirectXMath is header-only, so the library is compiled INTO each harness
# TU: those objects (and DirectXSH.o) must carry -fsanitize=fuzzer-no-link, unconditionally (also with
# SANITIZER_FLAGS empty), or Mayhem records 0 edges. $LIB_FUZZING_ENGINE alone only links libFuzzer.
FUZZ_COV="-fsanitize=fuzzer-no-link"
: "${SAL_INCLUDE:=$(ls -d /opt/toolchains/deps/sal-*/include | head -n1)}"
[ -f "$SAL_INCLUDE/sal.h" ] || { echo "sal.h not found under $SAL_INCLUDE" >&2; exit 1; }

cd "$SRC"
OUT="$SRC/out"
OBJ="$OUT/obj"
mkdir -p "$OUT" "$OBJ"

INCS=(-I"$SRC/Inc" -I"$SRC/SHMath" -I"$SRC/XDSP" -I"$SRC/mayhem/harnesses" -isystem "$SAL_INCLUDE")
CXXSTD=(-std=c++17)

# 1) The project's one compiled TU, instrumented like the harnesses.
# shellcheck disable=SC2086
$CXX "${CXXSTD[@]}" -O1 $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "${INCS[@]}" -c "$SRC/SHMath/DirectXSH.cpp" -o "$OBJ/DirectXSH.o"
# shellcheck disable=SC2086
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OBJ/lsan_off.o"
# shellcheck disable=SC2086
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"

# 2) Each harness twice: libFuzzer binary and run-once standalone reproducer.
for h in fuzz_packed_vector fuzz_half_stream fuzz_transform_stream fuzz_collision fuzz_sh fuzz_xdsp; do
  extra=()
  [ "$h" = fuzz_sh ] && extra=("$OBJ/DirectXSH.o")
  # shellcheck disable=SC2086
  $CXX "${CXXSTD[@]}" -O1 $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "${INCS[@]}" -c "$SRC/mayhem/harnesses/$h.cpp" -o "$OBJ/$h.o"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OBJ/$h.o" "${extra[@]}" "$OBJ/lsan_off.o" -o "$OUT/$h"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "$OBJ/$h.o" "${extra[@]}" "$OBJ/lsan_off.o" "$OBJ/standalone_main.o" -o "$OUT/$h-standalone"
done

# 3) Upstream's test suite (walbourn/directxmathtest), the functional oracle for test.sh, with the
# project's normal flags (no sanitizers, no SanCov). Upstream CI clones it into the gitignored /Tests and
# configures it there (wsl.yml, preset x64-Release-Linux); its CMakeLists requires DirectXMath to be its
# parent directory (headertest/ resolves it as ../.., so a symlink won't do). The Dockerfile caches a
# pinned copy under /opt/toolchains/deps/directxmathtest-*/src; copy it in as /Tests (gitignored, so it
# is recreated after `git clean -ffdX`) unless a checkout is already there, and build out of tree in
# out/tests.
: "${DXMT_SRC:=$(ls -d /opt/toolchains/deps/directxmathtest-*/src | head -n1)}"
[ -f "$DXMT_SRC/CMakeLists.txt" ] || { echo "directxmathtest not found under $DXMT_SRC" >&2; exit 1; }
if [ ! -e "$SRC/Tests/CMakeLists.txt" ]; then rm -rf "$SRC/Tests"; cp -R "$DXMT_SRC" "$SRC/Tests"; fi
# The suite FetchContent-downloads sal.h ("salheader") on non-Windows; point it at the cached copy, offline.
cmake -S "$SRC/Tests" -B "$OUT/tests" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDXMATH_ARCHITECTURE=x64 \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DFETCHCONTENT_SOURCE_DIR_SALHEADER="$SAL_INCLUDE" \
  -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS"
cmake --build "$OUT/tests" -j"$MAYHEM_JOBS"

# 4) Known-answer self-test (an extra check alongside upstream's suite), with normal flags.
# shellcheck disable=SC2086
$CXX "${CXXSTD[@]}" -O2 $COVERAGE_FLAGS "${INCS[@]}" "$SRC/mayhem/selftest.cpp" "$SRC/SHMath/DirectXSH.cpp" -o "$OUT/dxm_selftest"
echo "built: $(ls "$OUT" | tr '\n' ' ')"
