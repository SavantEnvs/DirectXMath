// SHMath (DirectXSH.cpp): spherical-harmonic evaluation, rotation, products and light projection
// for orders 2..6. The order byte picks the order (the API asserts XM_SH_MINORDER..XM_SH_MAXORDER);
// coefficient arrays and results are exact-size heap float[order*order] buffers.
#include "fuzz_common.h"
#include "DirectXSH.h"

using namespace DirectX;

static HeapBuf Coeffs(FuzzedDataProvider &fdp, size_t n) { return ExactCopy(fdp, n * sizeof(float)); }
static float *F(HeapBuf &b) { return reinterpret_cast<float *>(b.get()); }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 2) return 0;
  FuzzedDataProvider fdp(data, size);
  const size_t order = fdp.ConsumeIntegralInRange<size_t>(XM_SH_MINORDER, XM_SH_MAXORDER);
  const size_t n = order * order;
  const int op = fdp.ConsumeIntegralInRange<int>(0, 9);
  HeapBuf a = Coeffs(fdp, n), b = Coeffs(fdp, n);
  HeapBuf r = ExactAlloc(n * sizeof(float)), g = ExactAlloc(n * sizeof(float)), bl = ExactAlloc(n * sizeof(float));
  volatile float sink = 0;
  switch (op) {
  case 0: XMSHEvalDirection(F(r), order, RawVector(fdp)); break;
  case 1: XMSHRotate(F(r), order, RawMatrix(fdp), F(a)); break;
  case 2: XMSHRotateZ(F(r), order, RawFloat(fdp), F(a)); break;
  case 3: XMSHAdd(F(r), order, F(a), F(b)); XMSHScale(F(g), order, F(r), RawFloat(fdp)); break;
  case 4: sink = XMSHDot(order, F(a), F(b)); break;
  case 5: XMSHMultiply(F(r), order, F(a), F(b)); break;
  case 6: XMSHEvalDirectionalLight(order, RawVector(fdp), RawVector(fdp), F(r), fdp.ConsumeBool() ? F(g) : nullptr, fdp.ConsumeBool() ? F(bl) : nullptr); break;
  case 7: { XMVECTOR p = RawVector(fdp); float rad = RawFloat(fdp); XMSHEvalSphericalLight(order, p, rad, RawVector(fdp), F(r), F(g), F(bl)); break; }
  case 8: { XMVECTOR d = RawVector(fdp); float rad = RawFloat(fdp); XMSHEvalConeLight(order, d, rad, RawVector(fdp), F(r), F(g), F(bl)); break; }
  default: { XMVECTOR d = RawVector(fdp), top = RawVector(fdp); XMSHEvalHemisphereLight(order, d, top, RawVector(fdp), F(r), F(g), F(bl)); break; }
  }
  (void)sink;
  return 0;
}
