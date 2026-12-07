// XDSP (XDSP.h): FFTInterleaved / IFFTDeinterleaved / FFTPolar and the unity table, for FFT lengths
// 2^2..2^9 and 1..6 channels. The documented preconditions (asserted by XDSP.h) are honoured:
// uLog2Length in [2, 9], uChannelCount in [1, 6], 16-byte aligned buffers. Sample buffers are
// exact-size aligned heap allocations filled from the input.
#include "fuzz_common.h"
#include <cerrno>
#include <cstdio>

// XDSP.h calls the Windows CRT's bounds-checked memcpy_s, which glibc lacks. This stand-in keeps its
// contract: a copy larger than the destination is a runtime-constraint violation, which the CRT's
// default invalid-parameter handler turns into a process abort.
static inline int memcpy_s(void *dest, size_t destsz, const void *src, size_t count) {
  if (count > destsz) { std::fprintf(stderr, "memcpy_s: count %zu > destsz %zu\n", count, destsz); std::abort(); }
  std::memcpy(dest, src, count);
  return 0;
}
#include "XDSP.h"

using namespace DirectX;
using namespace XDSP;

static XMVECTOR *AlignedVecs(size_t n) {
  return static_cast<XMVECTOR *>(std::aligned_alloc(16, n * sizeof(XMVECTOR)));
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 2) return 0;
  FuzzedDataProvider fdp(data, size);
  const size_t log2 = fdp.ConsumeIntegralInRange<size_t>(2, 9);
  const size_t channels = fdp.ConsumeIntegralInRange<size_t>(1, 6);
  const size_t len = size_t(1) << log2;
  const size_t nv = (len * channels) / 4;

  // The unity table is only defined (and only read) for lengths > 16 (FFTInitializeUnityTable asserts it);
  // shorter FFTs use the fixed FFT4/8/16 kernels but still require a non-null aligned table pointer.
  XMVECTOR *unity = AlignedVecs(len);
  std::memset(unity, 0, len * sizeof(XMVECTOR));
  if (len > 16) FFTInitializeUnityTable(unity, len);
  XMVECTOR *re = AlignedVecs(nv), *im = AlignedVecs(nv), *polar = AlignedVecs(len / 4);
  std::memset(re, 0, nv * sizeof(XMVECTOR));
  std::vector<uint8_t> b = fdp.ConsumeBytes<uint8_t>(nv * sizeof(XMVECTOR));
  if (!b.empty()) std::memcpy(re, b.data(), b.size());

  FFTInterleaved(re, im, unity, channels, log2);
  FFTPolar(polar, re, im, len);
  IFFTDeinterleaved(re, im, unity, channels, log2);

  std::free(unity); std::free(re); std::free(im); std::free(polar);
  return 0;
}
