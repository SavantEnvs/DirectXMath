// XMConvertHalfToFloatStream / XMConvertFloatToHalfStream (DirectXPackedVector.inl): the SSE/F16C
// stream converters with their stride and tail handling. Input: direction, strides, count, then the
// payload, copied into an exact-size heap input buffer; the output buffer is exact-size too.
#include "fuzz_common.h"
#include "DirectXPackedVector.h"

using namespace DirectX;
using namespace DirectX::PackedVector;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 4) return 0;
  FuzzedDataProvider fdp(data, size);
  const bool toFloat = fdp.ConsumeBool();
  // Strides: the API asserts stride >= element size; keep them element-aligned (half: 2, float: 4).
  const size_t extraIn = fdp.ConsumeIntegralInRange<size_t>(0, 3);
  const size_t extraOut = fdp.ConsumeIntegralInRange<size_t>(0, 3);
  const size_t count = fdp.ConsumeIntegralInRange<size_t>(1, 256);
  if (toFloat) {
    const size_t inStride = sizeof(HALF) * (1 + extraIn), outStride = sizeof(float) * (1 + extraOut);
    HeapBuf in = ExactCopy(fdp, sizeof(HALF) + inStride * (count - 1));
    HeapBuf out = ExactAlloc(sizeof(float) + outStride * (count - 1));
    XMConvertHalfToFloatStream(reinterpret_cast<float *>(out.get()), outStride,
                               reinterpret_cast<const HALF *>(in.get()), inStride, count);
  } else {
    const size_t inStride = sizeof(float) * (1 + extraIn), outStride = sizeof(HALF) * (1 + extraOut);
    HeapBuf in = ExactCopy(fdp, sizeof(float) + inStride * (count - 1));
    HeapBuf out = ExactAlloc(sizeof(HALF) + outStride * (count - 1));
    XMConvertFloatToHalfStream(reinterpret_cast<HALF *>(out.get()), outStride,
                               reinterpret_cast<const float *>(in.get()), inStride, count);
  }
  return 0;
}
