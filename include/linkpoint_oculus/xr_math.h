// xr_math.h — per-eye view / projection math for linkpoint-oculus.
//
// This mirrors the pinned linkpoint-base XR seam (design section 9,
// LpXrEyeView / lp_xr_eye_view / lp_xr_fov_to_projection in
// linkpoint_base.h) so the shell and the core agree exactly:
//   * SL world, z-up, metres. Identity head orientation looks along
//     +X with up +Z. Quaternions are [x, y, z, w], right-handed.
//   * forward = q*(1,0,0), up = q*(0,0,1), right = q*(0,1,0).
//   * Left eye = head - (IPD/2)*right, right eye = head + (IPD/2)*right.
//   * Default IPD 0.064 m is a FALLBACK ONLY — the live path uses the
//     per-eye poses from xrLocateViews verbatim (the runtime already
//     applies the wearer's IPD).
//   * Projection is the asymmetric frustum from the runtime FOV,
//     row-major double[16], OpenGL clip convention.
// When the base DLL is linked, the shell prefers the lp_xr_* exports;
// this header is the shell-side copy used by the probe harness and
// the flat fallback, and the harness pins it to the seam's published
// test vectors (T1-T3) so the two can never silently drift.
#pragma once

#include <cmath>
#include <cstddef>

namespace lpoculus {

inline constexpr double kDefaultIpdMeters = 0.064;  // LP_XR_DEFAULT_IPD_METERS

struct Vec3 {
    double x = 0.0, y = 0.0, z = 0.0;
};

struct EyeView {
    double eye[3] = {0.0, 0.0, 0.0};
    double target[3] = {0.0, 0.0, 0.0};
    double up[3] = {0.0, 0.0, 1.0};
};

struct Fov {
    double angle_left = 0.0;   // radians, negative
    double angle_right = 0.0;  // radians, positive
    double angle_up = 0.0;     // radians, positive
    double angle_down = 0.0;   // radians, negative
};

inline bool finite3(const double v[3]) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

// Rotates v by quaternion q ([x,y,z,w]). q is normalised first; a
// zero-norm quaternion is the identity, never a crash (seam rule).
inline bool rotate_vector(const double q[4], const double v[3], double out[3]) {
    if (!q || !v || !out || !finite3(v)) return false;
    if (!std::isfinite(q[0]) || !std::isfinite(q[1]) || !std::isfinite(q[2]) ||
        !std::isfinite(q[3]))
        return false;
    const double n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    double x = 0.0, y = 0.0, z = 0.0, w = 1.0;
    if (n > 0.0) { x = q[0] / n; y = q[1] / n; z = q[2] / n; w = q[3] / n; }
    // out = v + 2 * cross(q.xyz, cross(q.xyz, v) + w*v)
    const double cx = y * v[2] - z * v[1];
    const double cy = z * v[0] - x * v[2];
    const double cz = x * v[1] - y * v[0];
    const double dx = cx + w * v[0], dy = cy + w * v[1], dz = cz + w * v[2];
    out[0] = v[0] + 2.0 * (y * dz - z * dy);
    out[1] = v[1] + 2.0 * (z * dx - x * dz);
    out[2] = v[2] + 2.0 * (x * dy - y * dx);
    return true;
}

// One eye's lookAt triple from a head pose. eye: 0 = left, 1 = right.
inline bool eye_view(const double head_position[3], const double head_orientation[4],
                     int eye, double ipd_meters, EyeView* out) {
    if (!head_position || !head_orientation || !out) return false;
    if (!finite3(head_position) || !std::isfinite(ipd_meters) || ipd_meters < 0.0) return false;
    if (eye != 0 && eye != 1) return false;
    double forward[3], right[3], up[3];
    const double kX[3] = {1.0, 0.0, 0.0};
    const double kY[3] = {0.0, 1.0, 0.0};
    const double kZ[3] = {0.0, 0.0, 1.0};
    if (!rotate_vector(head_orientation, kX, forward)) return false;
    if (!rotate_vector(head_orientation, kY, right)) return false;
    if (!rotate_vector(head_orientation, kZ, up)) return false;
    const double side = (eye == 0 ? -0.5 : 0.5) * ipd_meters;
    for (int i = 0; i < 3; ++i) {
        out->eye[i] = head_position[i] + side * right[i];
        out->target[i] = out->eye[i] + forward[i];
        out->up[i] = up[i];
    }
    return true;
}

// Asymmetric-frustum projection from a runtime per-eye FOV.
// Row-major double[16], OpenGL clip convention (near -> -1, far -> +1).
inline bool fov_to_projection(const Fov& fov, double near_m, double far_m, double out[16]) {
    if (!out) return false;
    if (!(near_m > 0.0) || !(far_m > near_m)) return false;
    const double l = std::tan(fov.angle_left), r = std::tan(fov.angle_right);
    const double b = std::tan(fov.angle_down), t = std::tan(fov.angle_up);
    if (!std::isfinite(l + r + b + t)) return false;
    if ((r - l) <= 0.0 || (t - b) <= 0.0) return false;
    // Identical values to the seam stub's xr_frustum(): it scales the
    // tangents by near first (left = near*tan, out[0] = 2*near/(r-l)),
    // which cancels to the same numbers written here.
    for (int i = 0; i < 16; ++i) out[i] = 0.0;
    out[0] = 2.0 / (r - l);
    out[2] = (r + l) / (r - l);
    out[5] = 2.0 / (t - b);
    out[6] = (t + b) / (t - b);
    out[10] = -(far_m + near_m) / (far_m - near_m);
    out[11] = -2.0 * far_m * near_m / (far_m - near_m);
    out[14] = -1.0;
    return true;
}

// Projects a view-space point through a row-major 4x4 to NDC,
// dividing by w (lp_xr_project).
inline bool project(const double m[16], double x, double y, double z, double out_ndc[3]) {
    if (!m || !out_ndc) return false;
    const double w = m[12] * x + m[13] * y + m[14] * z + m[15];
    if (w == 0.0 || !std::isfinite(w)) return false;
    out_ndc[0] = (m[0] * x + m[1] * y + m[2] * z + m[3]) / w;
    out_ndc[1] = (m[4] * x + m[5] * y + m[6] * z + m[7]) / w;
    out_ndc[2] = (m[8] * x + m[9] * y + m[10] * z + m[11]) / w;
    return true;
}

}  // namespace lpoculus
