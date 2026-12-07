// DirectX::PackedVector XMLoad*/XMStore* over every packed format (DirectXPackedVector.inl).
// Byte 0 picks the format; the next sizeof(T) bytes become an exact-size heap T that is loaded,
// stored into another exact-size heap T, and the remaining bytes give a vector that is stored
// and reloaded. Reaches the 16-bit packed over-read fixed upstream in 77faf5af62.
#include "fuzz_common.h"
#include "DirectXPackedVector.h"

using namespace DirectX;
using namespace DirectX::PackedVector;

template <typename T, XMVECTOR (XM_CALLCONV *Load)(const T *), void (XM_CALLCONV *Store)(T *, FXMVECTOR)>
static void RoundTrip(FuzzedDataProvider &fdp) {
  HeapBuf src = ExactCopy(fdp, sizeof(T));
  XMVECTOR v = Load(reinterpret_cast<const T *>(src.get()));
  HeapBuf dst = ExactAlloc(sizeof(T));
  Store(reinterpret_cast<T *>(dst.get()), v);
  XMVECTOR w = RawVector(fdp);
  HeapBuf dst2 = ExactAlloc(sizeof(T));
  Store(reinterpret_cast<T *>(dst2.get()), w);
  XMVECTOR back = Load(reinterpret_cast<const T *>(dst2.get()));
  volatile float sink = XMVectorGetX(back) + XMVectorGetW(v);
  (void)sink;
}

#define RT(T) RoundTrip<T, XMLoad##T, XMStore##T>
using Fn = void (*)(FuzzedDataProvider &);
static const Fn kFns[] = {
  RoundTrip<XMCOLOR, XMLoadColor, XMStoreColor>,
  RoundTrip<XMHALF2, XMLoadHalf2, XMStoreHalf2>,
  RoundTrip<XMSHORTN2, XMLoadShortN2, XMStoreShortN2>,
  RoundTrip<XMSHORT2, XMLoadShort2, XMStoreShort2>,
  RoundTrip<XMUSHORTN2, XMLoadUShortN2, XMStoreUShortN2>,
  RoundTrip<XMUSHORT2, XMLoadUShort2, XMStoreUShort2>,
  RoundTrip<XMBYTEN2, XMLoadByteN2, XMStoreByteN2>,
  RoundTrip<XMBYTE2, XMLoadByte2, XMStoreByte2>,
  RoundTrip<XMUBYTEN2, XMLoadUByteN2, XMStoreUByteN2>,
  RoundTrip<XMUBYTE2, XMLoadUByte2, XMStoreUByte2>,
  RoundTrip<XMU565, XMLoadU565, XMStoreU565>,
  RoundTrip<XMFLOAT3PK, XMLoadFloat3PK, XMStoreFloat3PK>,
  RoundTrip<XMFLOAT3SE, XMLoadFloat3SE, XMStoreFloat3SE>,
  RoundTrip<XMHALF4, XMLoadHalf4, XMStoreHalf4>,
  RoundTrip<XMSHORTN4, XMLoadShortN4, XMStoreShortN4>,
  RoundTrip<XMSHORT4, XMLoadShort4, XMStoreShort4>,
  RoundTrip<XMUSHORTN4, XMLoadUShortN4, XMStoreUShortN4>,
  RoundTrip<XMUSHORT4, XMLoadUShort4, XMStoreUShort4>,
  RoundTrip<XMXDECN4, XMLoadXDecN4, XMStoreXDecN4>,
  RoundTrip<XMUDECN4, XMLoadUDecN4, XMStoreUDecN4>,
  RoundTrip<XMUDEC4, XMLoadUDec4, XMStoreUDec4>,
  RoundTrip<XMBYTEN4, XMLoadByteN4, XMStoreByteN4>,
  RoundTrip<XMBYTE4, XMLoadByte4, XMStoreByte4>,
  RoundTrip<XMUBYTEN4, XMLoadUByteN4, XMStoreUByteN4>,
  RoundTrip<XMUBYTE4, XMLoadUByte4, XMStoreUByte4>,
  RoundTrip<XMUNIBBLE4, XMLoadUNibble4, XMStoreUNibble4>,
  RoundTrip<XMU555, XMLoadU555, XMStoreU555>,
};

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return 0;
  FuzzedDataProvider fdp(data, size);
  kFns[fdp.ConsumeIntegralInRange<size_t>(0, sizeof(kFns) / sizeof(kFns[0]) - 1)](fdp);
  return 0;
}
