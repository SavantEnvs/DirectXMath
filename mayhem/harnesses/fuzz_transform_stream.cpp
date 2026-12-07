// XMVector{2,3,4}Transform*Stream, XMVector3Project/UnprojectStream, XMPlaneTransformStream
// (DirectXMathVector.inl / DirectXMathMisc.inl): the SSE stream loops with their aligned/unaligned,
// strided and tail paths. Input: selector, strides, count, matrix, then the points, copied into an
// exact-size heap buffer of sizeof(in) + inStride*(count-1); the output buffer is sized the same way.
#include "fuzz_common.h"

using namespace DirectX;

template <typename In, typename Out, typename F>
static void Run(FuzzedDataProvider &fdp, F call) {
  // Strides: >= element size (asserted by the API) and float-aligned.
  const size_t inStride = sizeof(In) + 4 * fdp.ConsumeIntegralInRange<size_t>(0, 4);
  const size_t outStride = sizeof(Out) + 4 * fdp.ConsumeIntegralInRange<size_t>(0, 4);
  const size_t count = fdp.ConsumeIntegralInRange<size_t>(1, 64);
  XMMATRIX m = RawMatrix(fdp);
  HeapBuf in = ExactCopy(fdp, sizeof(In) + inStride * (count - 1));
  HeapBuf out = ExactAlloc(sizeof(Out) + outStride * (count - 1));
  call(reinterpret_cast<Out *>(out.get()), outStride, reinterpret_cast<const In *>(in.get()), inStride, count, m, fdp);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 2) return 0;
  FuzzedDataProvider fdp(data, size);
  switch (fdp.ConsumeIntegralInRange<int>(0, 10)) {
  case 0: Run<XMFLOAT2, XMFLOAT4>(fdp, [](XMFLOAT4 *o, size_t os, const XMFLOAT2 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector2TransformStream(o, os, i, is, n, m); }); break;
  case 1: Run<XMFLOAT2, XMFLOAT2>(fdp, [](XMFLOAT2 *o, size_t os, const XMFLOAT2 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector2TransformCoordStream(o, os, i, is, n, m); }); break;
  case 2: Run<XMFLOAT2, XMFLOAT2>(fdp, [](XMFLOAT2 *o, size_t os, const XMFLOAT2 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector2TransformNormalStream(o, os, i, is, n, m); }); break;
  case 3: Run<XMFLOAT3, XMFLOAT4>(fdp, [](XMFLOAT4 *o, size_t os, const XMFLOAT3 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector3TransformStream(o, os, i, is, n, m); }); break;
  case 4: Run<XMFLOAT3, XMFLOAT3>(fdp, [](XMFLOAT3 *o, size_t os, const XMFLOAT3 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector3TransformCoordStream(o, os, i, is, n, m); }); break;
  case 5: Run<XMFLOAT3, XMFLOAT3>(fdp, [](XMFLOAT3 *o, size_t os, const XMFLOAT3 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector3TransformNormalStream(o, os, i, is, n, m); }); break;
  case 6: Run<XMFLOAT4, XMFLOAT4>(fdp, [](XMFLOAT4 *o, size_t os, const XMFLOAT4 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMVector4TransformStream(o, os, i, is, n, m); }); break;
  case 7: Run<XMFLOAT4, XMFLOAT4>(fdp, [](XMFLOAT4 *o, size_t os, const XMFLOAT4 *i, size_t is, size_t n, XMMATRIX m, FuzzedDataProvider &) { XMPlaneTransformStream(o, os, i, is, n, m); }); break;
  case 8:
  case 9: {
    const bool project = fdp.ConsumeBool();
    Run<XMFLOAT3, XMFLOAT3>(fdp, [project](XMFLOAT3 *o, size_t os, const XMFLOAT3 *i, size_t is, size_t n, XMMATRIX proj, FuzzedDataProvider &f) {
      float vx = RawFloat(f), vy = RawFloat(f), vw = RawFloat(f), vh = RawFloat(f), zmin = RawFloat(f), zmax = RawFloat(f);
      XMMATRIX view = RawMatrix(f), world = RawMatrix(f);
      if (project) XMVector3ProjectStream(o, os, i, is, n, vx, vy, vw, vh, zmin, zmax, proj, view, world);
      else XMVector3UnprojectStream(o, os, i, is, n, vx, vy, vw, vh, zmin, zmax, proj, view, world);
    });
    break;
  }
  default: {
    // Aligned variants: XMLoadFloat4A/XMStoreFloat4A over a 16-byte aligned exact-size buffer.
    XMFLOAT4A *a = static_cast<XMFLOAT4A *>(std::aligned_alloc(16, sizeof(XMFLOAT4A)));
    std::vector<uint8_t> b = fdp.ConsumeBytes<uint8_t>(sizeof(XMFLOAT4A));
    std::memset(a, 0, sizeof *a);
    std::memcpy(a, b.data(), b.size());
    XMMATRIX m = RawMatrix(fdp);
    XMStoreFloat4A(a, XMVector4Transform(XMLoadFloat4A(a), m));
    std::free(a);
  }
  }
  return 0;
}
