// DirectXCollision (DirectXCollision.inl): BoundingSphere/BoundingBox/BoundingOrientedBox
// ::CreateFromPoints over an exact-size heap point cloud with a fuzzed stride (OBB covariance /
// eigen solve included), then Intersects/Contains/Transform between the three volumes, a frustum
// built from a fuzzed projection matrix, and ray/triangle/plane tests.
//
// Floats are finite (the volumes' contracts assert unit quaternions/directions, which NaN can never
// satisfy); rotations and directions are normalised from fuzzed non-degenerate vectors, as the API
// requires (asserts XMQuaternionIsUnit / XMVector3IsUnit).
#include "fuzz_common.h"
#include "DirectXCollision.h"

using namespace DirectX;

static XMVECTOR Vec3(FuzzedDataProvider &fdp) {
  float x = FiniteFloat(fdp), y = FiniteFloat(fdp), z = FiniteFloat(fdp);
  return XMVectorSet(x, y, z, 0.f);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 4) return 0;
  FuzzedDataProvider fdp(data, size);

  const size_t stride = sizeof(XMFLOAT3) + 4 * fdp.ConsumeIntegralInRange<size_t>(0, 3);
  const size_t count = fdp.ConsumeIntegralInRange<size_t>(1, 48);
  const size_t bytes = sizeof(XMFLOAT3) + stride * (count - 1);
  HeapBuf pts = ExactAlloc(bytes);
  for (size_t i = 0; i < count; ++i) {
    XMFLOAT3 p(FiniteFloat(fdp), FiniteFloat(fdp), FiniteFloat(fdp));
    std::memcpy(pts.get() + i * stride, &p, sizeof p);
  }
  const XMFLOAT3 *pp = reinterpret_cast<const XMFLOAT3 *>(pts.get());

  BoundingSphere sphere;
  BoundingSphere::CreateFromPoints(sphere, count, pp, stride);
  BoundingBox box;
  BoundingBox::CreateFromPoints(box, count, pp, stride);
  BoundingOrientedBox obox;
  BoundingOrientedBox::CreateFromPoints(obox, count, pp, stride);

  // Containment of every point (exercises Contains(FXMVECTOR) on each volume).
  volatile int sink = 0;
  for (size_t i = 0; i < count; ++i) {
    XMVECTOR p = XMLoadFloat3(reinterpret_cast<const XMFLOAT3 *>(pts.get() + i * stride));
    sink += sphere.Contains(p) + box.Contains(p) + obox.Contains(p);
  }

  // A frustum from a fuzzed (finite) projection, plus a second sphere/box.
  XMFLOAT4X4 pm;
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) pm.m[r][c] = FiniteFloat(fdp, 64.f);
  BoundingFrustum frustum(XMLoadFloat4x4(&pm), fdp.ConsumeBool());

  BoundingSphere s2(XMFLOAT3(FiniteFloat(fdp), FiniteFloat(fdp), FiniteFloat(fdp)), FiniteFloat(fdp, 512.f) + 512.f);
  XMVECTOR mn = Vec3(fdp), mx = Vec3(fdp);
  BoundingBox b2;
  BoundingBox::CreateFromPoints(b2, XMVectorMin(mn, mx), XMVectorMax(mn, mx));
  BoundingSphere::CreateMerged(s2, s2, sphere);
  BoundingBox::CreateMerged(b2, b2, box);

  sink += sphere.Intersects(box) + sphere.Intersects(obox) + sphere.Intersects(frustum) + sphere.Contains(s2);
  sink += box.Intersects(obox) + box.Intersects(frustum) + box.Contains(b2) + box.Contains(sphere);
  sink += obox.Intersects(obox) + obox.Intersects(frustum) + obox.Contains(box) + obox.Contains(sphere);
  sink += frustum.Contains(sphere) + frustum.Contains(box) + frustum.Contains(obox) + frustum.Intersects(frustum);

  // Rays and triangles: directions normalised from a non-zero vector (API asserts unit length);
  // triangle tests need a non-degenerate triangle (BoundingSphere::Intersects(V0,V1,V2) asserts a
  // non-zero normal).
  XMVECTOR origin = Vec3(fdp);
  XMVECTOR dir = Vec3(fdp);
  XMVECTOR v0 = Vec3(fdp), v1 = Vec3(fdp), v2 = Vec3(fdp);
  const bool tri = !XMVector3Equal(XMVector3Cross(XMVectorSubtract(v1, v0), XMVectorSubtract(v2, v0)), XMVectorZero()) &&
                   !XMVector3Equal(XMVector3Normalize(XMVector3Cross(XMVectorSubtract(v1, v0), XMVectorSubtract(v2, v0))), XMVectorZero());
  if (XMVectorGetX(XMVector3LengthSq(dir)) > 1e-3f) {
    dir = XMVector3Normalize(dir);
    float d = 0;
    sink += sphere.Intersects(origin, dir, d) + box.Intersects(origin, dir, d) + obox.Intersects(origin, dir, d);
    sink += frustum.Intersects(origin, dir, d);
    if (tri) sink += TriangleTests::Intersects(origin, dir, v0, v1, v2, d);
  }
  if (tri) {
    sink += sphere.Intersects(v0, v1, v2) + box.Intersects(v0, v1, v2) + obox.Intersects(v0, v1, v2) + frustum.Intersects(v0, v1, v2);
    XMVECTOR u0 = Vec3(fdp), u1 = Vec3(fdp), u2 = Vec3(fdp);
    sink += TriangleTests::Intersects(v0, v1, v2, u0, u1, u2);
    XMVECTOR p[6];
    for (auto &x : p) x = Vec3(fdp);
    sink += TriangleTests::ContainedBy(v0, v1, v2, p[0], p[1], p[2], p[3], p[4], p[5]);
  }

  XMVECTOR n = Vec3(fdp);
  if (XMVectorGetX(XMVector3LengthSq(n)) > 1e-3f) {
    XMVECTOR plane = XMPlaneNormalize(XMVectorSetW(n, FiniteFloat(fdp)));
    sink += sphere.Intersects(plane) + box.Intersects(plane) + obox.Intersects(plane) + frustum.Intersects(plane);
  }

  // Transform each volume by a fuzzed rigid transform (unit quaternion as the API asserts).
  XMVECTOR q = XMVectorSet(FiniteFloat(fdp), FiniteFloat(fdp), FiniteFloat(fdp), FiniteFloat(fdp));
  if (XMVectorGetX(XMVector4LengthSq(q)) > 1e-3f) {
    q = XMQuaternionNormalize(q);
    float scale = fdp.ConsumeFloatingPointInRange<float>(0.001f, 64.f);
    XMVECTOR t = Vec3(fdp);
    BoundingSphere ts; sphere.Transform(ts, scale, q, t);
    BoundingOrientedBox tob; obox.Transform(tob, scale, q, t);
    BoundingFrustum tf; frustum.Transform(tf, scale, q, t);
    BoundingBox tb; box.Transform(tb, XMMatrixAffineTransformation(XMVectorReplicate(scale), XMVectorZero(), q, t));
    XMFLOAT3 corners[BoundingOrientedBox::CORNER_COUNT];
    tob.GetCorners(corners);
    XMFLOAT3 fc[BoundingFrustum::CORNER_COUNT];
    tf.GetCorners(fc);
    sink += tob.Intersects(tf) + tb.Intersects(ts) + tf.Contains(tob);
  }
  (void)sink;
  return 0;
}
