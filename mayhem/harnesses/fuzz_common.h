// Shared helpers for the DirectXMath fuzz harnesses.
// Every buffer handed to the library is a fresh heap allocation of EXACTLY the size the API
// contract names, so ASan sees any read or write past it (the libFuzzer data pointer or a stack
// variable would hide a small over-read such as the one fixed upstream in 77faf5af62).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
#include <fuzzer/FuzzedDataProvider.h>
#include "DirectXMath.h"

struct FreeDeleter { void operator()(void *p) const { std::free(p); } };
using HeapBuf = std::unique_ptr<uint8_t, FreeDeleter>;

// Exact-size heap copy of the next n bytes (zero-filled when the input runs out).
static inline HeapBuf ExactCopy(FuzzedDataProvider &fdp, size_t n) {
  HeapBuf b(static_cast<uint8_t *>(std::malloc(n ? n : 1)));
  std::vector<uint8_t> v = fdp.ConsumeBytes<uint8_t>(n);
  std::memset(b.get(), 0, n);
  if (!v.empty()) std::memcpy(b.get(), v.data(), v.size());
  return b;
}

static inline HeapBuf ExactAlloc(size_t n) {
  HeapBuf b(static_cast<uint8_t *>(std::malloc(n ? n : 1)));
  std::memset(b.get(), 0xA5, n);
  return b;
}

// Any float bit pattern, NaN/Inf included.
static inline float RawFloat(FuzzedDataProvider &fdp) {
  uint32_t u = fdp.ConsumeIntegral<uint32_t>();
  float f;
  std::memcpy(&f, &u, sizeof f);
  return f;
}

// A finite float in [-lim, lim]. Used where the API's contract asks for real geometry
// (DirectXCollision asserts unit quaternions/directions, which NaN can never satisfy).
static inline float FiniteFloat(FuzzedDataProvider &fdp, float lim = 1024.0f) {
  return fdp.ConsumeFloatingPointInRange<float>(-lim, lim);
}

static inline DirectX::XMVECTOR RawVector(FuzzedDataProvider &fdp) {
  float a = RawFloat(fdp), b = RawFloat(fdp), c = RawFloat(fdp), d = RawFloat(fdp);
  return DirectX::XMVectorSet(a, b, c, d);
}

static inline DirectX::XMMATRIX RawMatrix(FuzzedDataProvider &fdp) {
  DirectX::XMFLOAT4X4 m;
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) m.m[r][c] = RawFloat(fdp);
  return DirectX::XMLoadFloat4x4(&m);
}
