#pragma once
#include <algorithm>
#include <cmath>

namespace solis::camera::math {
  constexpr float pi = 3.14159265358979323846f;
  constexpr float radians(float degrees) {
    return degrees * pi / 180.f;
  }
  // Keep the horizontal field of view when opening up the top and bottom of the frame.
  inline float scaledVerticalFov(float degrees, float aspectScale) {
    if (aspectScale == 1.f || !std::isfinite(aspectScale) || aspectScale <= 0.f) return degrees;
    return std::clamp(2.f * std::atan(std::tan(radians(degrees) * .5f) * aspectScale) * 180.f / pi, 1.f, 179.f);
  }
  struct Vec3 {
    float x = 0, y = 0, z = 0;
  };
  struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
  };
  inline Vec3 operator+(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
  }
  inline Vec3 operator-(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
  }
  inline Vec3 operator*(Vec3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
  }
  inline float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }
  inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
  }
  inline bool finite(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
  }
  inline bool finite(Quat q) {
    return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w);
  }
  inline Vec3 normalized(Vec3 v, Vec3 fallback = {0, 0, 1}) {
    float d = dot(v, v);
    return finite(v) && d > 1e-10f ? v * (1.f / std::sqrt(d)) : fallback;
  }
  inline Quat normalized(Quat q) {
    float n = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (!finite(q) || n < 1e-10f) return {};
    float s = 1.f / std::sqrt(n);
    return {q.x * s, q.y * s, q.z * s, q.w * s};
  }
  inline Vec3 rotate(Quat q, Vec3 v) {
    q = normalized(q);
    Vec3 u{q.x, q.y, q.z};
    return v + cross(u, v) * (2.f * q.w) + cross(u, cross(u, v)) * 2.f;
  }
  inline Vec3 direction(float yaw, float pitch) {
    float y = radians(yaw), p = radians(pitch);
    return {std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)};
  }
  inline Quat lookRotation(Vec3 forward, Vec3 up = {0, 1, 0}) {
    auto f = normalized(forward);
    auto r = cross(up, f);
    if (dot(r, r) < 1e-8f) r = cross(std::fabs(f.y) > .9f ? Vec3{0, 0, 1} : Vec3{0, 1, 0}, f);
    r         = normalized(r, {1, 0, 0});
    auto u    = cross(f, r);
    float m00 = r.x, m01 = u.x, m02 = f.x, m10 = r.y, m11 = u.y, m12 = f.y, m20 = r.z, m21 = u.z, m22 = f.z;
    Quat q;
    float trace = m00 + m11 + m22;
    if (trace > 0) {
      float s = std::sqrt(trace + 1.f) * 2.f;
      q       = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, s * .25f};
    } else if (m00 > m11 && m00 > m22) {
      float s = std::sqrt(1.f + m00 - m11 - m22) * 2.f;
      q       = {s * .25f, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
    } else if (m11 > m22) {
      float s = std::sqrt(1.f + m11 - m00 - m22) * 2.f;
      q       = {(m01 + m10) / s, s * .25f, (m12 + m21) / s, (m02 - m20) / s};
    } else {
      float s = std::sqrt(1.f + m22 - m00 - m11) * 2.f;
      q       = {(m02 + m20) / s, (m12 + m21) / s, s * .25f, (m10 - m01) / s};
    }
    return normalized(q);
  }
  struct CameraPose {
    Vec3 position;
    Quat rotation;
  };
  // The formation's local +Z points toward the audience. Project it onto the floor
  // so the default view stays level even when a layout has a tilted transform.
  inline float stageHeading(Quat layoutRotation) {
    const Vec3 towardStage = rotate(layoutRotation, {0, 0, -1});
    return std::atan2(towardStage.x, towardStage.z) * 180.f / pi;
  }
  inline Vec3 frontRowPosition(Vec3 center, float heading) {
    return center + Vec3{0, 1.4f, 0} - direction(heading, 0) * 6.f;
  }
  inline Vec3 followPosition(Vec3 center, Vec3 previousBone, Vec3 bone, float dt) {
    const Vec3 movement = bone - previousBone;
    // Cut to a teleported performer or the first sample after a long pause.
    if (dot(movement, movement) > 2.f * 2.f || dt > .25f) return bone;
    if (dt <= 0.f) return center;
    // Integrate a 120 ms exponential response along the line between bone samples.
    // This keeps the same trailing distance for a moving performer across frame rates.
    const float step = dt / .12f;
    const float weight = -std::expm1(-step);
    return center + (previousBone - center) * weight + movement * (1.f - weight / step);
  }
  inline Vec3 limitLengthSquared(Vec3 v, float maxLengthSq) {
    const float lengthSq = dot(v, v);
    return lengthSq > maxLengthSq ? v * std::sqrt(maxLengthSq / lengthSq) : v;
  }
  inline CameraPose orbitPose(Vec3 bone, Vec3 center, float height, float stageYaw, float azimuth, float elevation, float distance, Vec3 offset) {
    const Vec3 forward = direction(stageYaw - azimuth, elevation);
    const Vec3 right = normalized(cross({0, 1, 0}, forward));
    const Vec3 up = cross(forward, right);
    const Vec3 arm = Vec3{0, height, 0} + right * offset.x + up * offset.y - forward * (distance + offset.z);
    // On a tight orbit, keep the delayed camera on its chosen side of the performer.
    const Vec3 bodyLag = limitLengthSquared(center - bone, .25f * .25f * dot(arm, arm));
    Vec3 eye = bone + arm + bodyLag;
    if (dot(bone - eye, bone - eye) < 1e-6f) eye = bone - forward * .05f;
    // Let the subject drift a little in frame while the camera catches up.
    // Limit the aiming error to about 0.7 degrees, even on a tight close-up.
    const Vec3 sight = bone - eye;
    const Vec3 aimLag = limitLengthSquared(bodyLag * .25f, .012f * .012f * dot(sight, sight));
    return {eye, lookRotation(sight + aimLag)};
  }
  inline int wrap(int index, int count) {
    return count > 0 ? (index % count + count) % count : 0;
  }
}
