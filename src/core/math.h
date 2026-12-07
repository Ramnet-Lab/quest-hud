#pragma once

namespace hud {

constexpr float kPi = 3.14159265358979323846f;

constexpr float degToRad(float deg) { return deg * kPi / 180.0f; }
constexpr float radToDeg(float rad) { return rad * 180.0f / kPi; }

struct Vec3 {
  float x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
Vec3 cross(Vec3 a, Vec3 b);

// Unit quaternion. OpenXR convention: right-handed, +Y up, -Z forward.
struct Quat {
  float x = 0, y = 0, z = 0, w = 1;
};

Quat operator*(Quat a, Quat b);
Vec3 rotate(Quat q, Vec3 v);

// Yaw about +Y (positive turns left), then pitch about +X (positive looks up).
Quat quatFromYawPitch(float yawRad, float pitchRad);

struct Pose {
  Vec3 position;
  Quat orientation;
};

// Direction the pose is facing (-Z rotated by its orientation).
inline Vec3 forward(const Pose& p) { return rotate(p.orientation, {0, 0, -1}); }

}  // namespace hud
