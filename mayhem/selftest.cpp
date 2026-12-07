// Known-answer functional checks for DirectXMath (the upstream test suite lives in a separate
// repository, walbourn/directxmathtest, so it is not part of this tree). Each CHECK prints
// PASS/FAIL with its name; mayhem/test.sh counts them. Values are the library's documented results.
#include <cmath>
#include <cstdio>
#include <cstring>
#include "DirectXMath.h"
#include "DirectXPackedVector.h"
#include "DirectXCollision.h"
#include "DirectXSH.h"
#include <cerrno>
#include <cstdlib>
static inline int memcpy_s(void *d, size_t ds, const void *s, size_t n) { if (n > ds) std::abort(); std::memcpy(d, s, n); return 0; }
#include "XDSP.h"

using namespace DirectX;
using namespace DirectX::PackedVector;

static int g_pass = 0, g_fail = 0;
#define CHECK(name, cond) do { if (cond) { ++g_pass; std::printf("PASS %s\n", name); } else { ++g_fail; std::printf("FAIL %s\n", name); } } while (0)
static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
static bool NearV(XMVECTOR v, float x, float y, float z, float w, float eps = 1e-4f) {
  return Near(XMVectorGetX(v), x, eps) && Near(XMVectorGetY(v), y, eps) && Near(XMVectorGetZ(v), z, eps) && Near(XMVectorGetW(v), w, eps);
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  // Packed vectors
  { XMUNIBBLE4 n; n.v = 0x4321; CHECK("unibble4_load", NearV(XMLoadUNibble4(&n), 1, 2, 3, 4)); }
  { XMUNIBBLE4 n; XMStoreUNibble4(&n, XMVectorSet(15, 0, 7, 9)); CHECK("unibble4_store", n.v == 0x970F); }
  { XMU565 c; c.v = 0xFFFF; CHECK("u565_load", NearV(XMLoadU565(&c), 31, 63, 31, 0)); }
  { XMU555 c; XMStoreU555(&c, XMVectorSet(31, 0, 31, 1)); CHECK("u555_store", c.v == 0xFC1F); }
  { XMBYTEN2 b; b.x = 127; b.y = -127; CHECK("byten2_load", NearV(XMLoadByteN2(&b), 1, -1, 0, 0)); }
  { XMUBYTE4 b; XMStoreUByte4(&b, XMVectorSet(1, 2, 3, 300)); CHECK("ubyte4_store_sat", b.x == 1 && b.y == 2 && b.z == 3 && b.w == 255); }
  { XMSHORTN4 s; XMStoreShortN4(&s, XMVectorSet(1, -1, 0.5f, 2)); CHECK("shortn4_store", s.x == 32767 && s.y == -32767 && s.z == 16384 && s.w == 32767); }
  { XMCOLOR c(0xFF804020u); CHECK("color_load", NearV(XMLoadColor(&c), 128 / 255.f, 64 / 255.f, 32 / 255.f, 1)); }
  { XMUDECN4 d; XMStoreUDecN4(&d, XMVectorSet(1, 0, 1, 1)); CHECK("udecn4_store", d.v == 0xFFF003FFu); }
  { XMFLOAT3PK p; XMStoreFloat3PK(&p, XMVectorSet(1, 2, 0.5f, 0)); CHECK("float3pk_roundtrip", NearV(XMLoadFloat3PK(&p), 1, 2, 0.5f, 0)); }
  { XMFLOAT3SE p; XMStoreFloat3SE(&p, XMVectorSet(1, 4, 0.25f, 0)); CHECK("float3se_roundtrip", NearV(XMLoadFloat3SE(&p), 1, 4, 0.25f, 1)); }
  // Half floats
  CHECK("half_one", XMConvertFloatToHalf(1.0f) == 0x3C00);
  CHECK("half_neg2", XMConvertFloatToHalf(-2.0f) == 0xC000);
  CHECK("half_to_float", XMConvertHalfToFloat(0x3555) > 0.333f && XMConvertHalfToFloat(0x3555) < 0.334f);
  {
    float in[5] = {0.f, 1.f, -2.f, 0.5f, 65504.f}; HALF h[5]; float back[5];
    XMConvertFloatToHalfStream(h, sizeof(HALF), in, sizeof(float), 5);
    XMConvertHalfToFloatStream(back, sizeof(float), h, sizeof(HALF), 5);
    CHECK("half_stream", h[1] == 0x3C00 && h[4] == 0x7BFF && back[2] == -2.f && back[4] == 65504.f);
  }
  // Matrices / transform streams
  {
    XMMATRIX t = XMMatrixTranslation(1, 2, 3);
    XMFLOAT3 in[3] = {{0, 0, 0}, {1, 1, 1}, {-1, 0, 2}}, out[3];
    XMVector3TransformCoordStream(out, sizeof(XMFLOAT3), in, sizeof(XMFLOAT3), 3, t);
    CHECK("transform_coord_stream", out[0].x == 1 && out[1].y == 3 && out[2].z == 5 && out[2].x == 0);
    XMFLOAT4 o4[3];
    XMVector3TransformStream(o4, sizeof(XMFLOAT4), in, sizeof(XMFLOAT3), 3, t);
    CHECK("transform_stream_w", o4[0].w == 1 && o4[1].x == 2);
  }
  {
    XMMATRIX r = XMMatrixRotationZ(XM_PIDIV2);
    CHECK("rotation_z", NearV(XMVector3Transform(XMVectorSet(1, 0, 0, 0), r), 0, 1, 0, 1));
    XMVECTOR det;
    XMMATRIX inv = XMMatrixInverse(&det, XMMatrixScaling(2, 4, 8));
    CHECK("matrix_inverse", Near(XMVectorGetX(det), 64) && NearV(inv.r[1], 0, 0.25f, 0, 0));
  }
  CHECK("dot3", Near(XMVectorGetX(XMVector3Dot(XMVectorSet(1, 2, 3, 0), XMVectorSet(4, 5, 6, 0))), 32));
  CHECK("cross3", NearV(XMVector3Cross(XMVectorSet(1, 0, 0, 0), XMVectorSet(0, 1, 0, 0)), 0, 0, 1, 0));
  CHECK("quat_slerp", NearV(XMQuaternionSlerp(XMQuaternionIdentity(), XMQuaternionRotationRollPitchYaw(0, 0, XM_PI / 2), 0.5f),
                            0, 0, std::sin(XM_PI / 8), std::cos(XM_PI / 8)));
  // Collision
  {
    XMFLOAT3 pts[4] = {{0, 0, 0}, {2, 0, 0}, {0, 4, 0}, {0, 0, 6}};
    BoundingBox b; BoundingBox::CreateFromPoints(b, 4, pts, sizeof(XMFLOAT3));
    CHECK("box_from_points", b.Center.x == 1 && b.Center.y == 2 && b.Center.z == 3 && b.Extents.z == 3);
    BoundingSphere s; BoundingSphere::CreateFromPoints(s, 4, pts, sizeof(XMFLOAT3));
    bool all = true; for (auto &p : pts) all = all && XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&p), XMLoadFloat3(&s.Center)))) <= s.Radius + 1e-3f;
    all = all && s.Radius >= 3.5f && s.Radius < 4.5f;
    CHECK("sphere_contains_points", all);
    CHECK("box_contains", b.Contains(XMVectorSet(1, 1, 1, 0)) == CONTAINS && b.Contains(XMVectorSet(5, 5, 5, 0)) == DISJOINT);
    float d = 0;
    CHECK("ray_box", b.Intersects(XMVectorSet(-5, 1, 1, 0), XMVectorSet(1, 0, 0, 0), d) && Near(d, 5));
    CHECK("ray_triangle", TriangleTests::Intersects(XMVectorSet(0.2f, 0.2f, -1, 0), XMVectorSet(0, 0, 1, 0),
                                                      XMVectorSet(0, 0, 0, 0), XMVectorSet(1, 0, 0, 0), XMVectorSet(0, 1, 0, 0), d) && Near(d, 1));
    BoundingSphere far(XMFLOAT3(100, 0, 0), 1);
    CHECK("sphere_box_disjoint", !far.Intersects(b));
  }
  // Spherical harmonics
  {
    float sh[9];
    XMSHEvalDirection(sh, 3, XMVectorSet(0, 0, 1, 0));
    CHECK("sh_eval_dc", Near(sh[0], 0.2820948f));
    CHECK("sh_eval_z", Near(std::fabs(sh[2]), 0.4886025f));
    float a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9}, b2[9] = {1, 1, 1, 1, 1, 1, 1, 1, 1}, r[9];
    CHECK("sh_dot", Near(XMSHDot(3, a, b2), 45));
    XMSHAdd(r, 3, a, b2); CHECK("sh_add", r[0] == 2 && r[8] == 10);
    XMSHScale(r, 3, a, 2); CHECK("sh_scale", r[4] == 10);
    XMSHRotateZ(r, 3, 0.f, a); CHECK("sh_rotz_identity", Near(r[3], 4) && Near(r[7], 8));
  }
  // XDSP FFT: a pure cosine at bin 1 of a 32-point FFT
  {
    alignas(16) XMVECTOR re[8], im[8], unity[32], mag[8];
    float *f = reinterpret_cast<float *>(re);
    for (int i = 0; i < 32; ++i) f[i] = std::cos(2 * XM_PI * i / 32.f);
    XDSP::FFTInitializeUnityTable(unity, 32);
    XDSP::FFTInterleaved(re, im, unity, 1, 5);
    XDSP::FFTPolar(mag, re, im, 32);
    float *m = reinterpret_cast<float *>(mag);
    CHECK("fft_bin1", Near(m[1], 1.0f, 1e-3f) && Near(m[0], 0, 1e-3f) && Near(m[3], 0, 1e-3f));
  }
  std::printf("SUMMARY passed=%d failed=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
