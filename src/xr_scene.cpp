// xr_scene.cpp — M2 coloured scene, both eyes.
// See the header for the contract. Pure logic: no OpenXR calls, no
// Filament calls, no sockets — the SDK build wires
// render_stereo_frame() into the frame loop's render leg, and the
// Filament leg implements SceneRenderer on Windows.
#include "linkpoint_oculus/xr_scene.h"

#include <cmath>

namespace lpoculus {

namespace {

// Cross product u x v.
void cross3(const double u[3], const double v[3], double out[3]) {
    out[0] = u[1] * v[2] - u[2] * v[1];
    out[1] = u[2] * v[0] - u[0] * v[2];
    out[2] = u[0] * v[1] - u[1] * v[0];
}

bool finite_colour3(const double c[3]) {
    return std::isfinite(c[0]) && std::isfinite(c[1]) && std::isfinite(c[2]);
}

}  // namespace

bool mat4_multiply(const double a[16], const double b[16], double out[16]) {
    if (!a || !b || !out) return false;
    double tmp[16];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            double sum = 0.0;
            for (int k = 0; k < 4; ++k) sum += a[r * 4 + k] * b[k * 4 + c];
            if (!std::isfinite(sum)) return false;
            tmp[r * 4 + c] = sum;
        }
    }
    for (int i = 0; i < 16; ++i) out[i] = tmp[i];
    return true;
}

bool mat4_translation(double x, double y, double z, double out[16]) {
    if (!out) return false;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    for (int i = 0; i < 16; ++i) out[i] = 0.0;
    out[0] = out[5] = out[10] = out[15] = 1.0;
    out[3] = x;
    out[7] = y;
    out[11] = z;
    return true;
}

bool mat4_rotation_z(double radians, double out[16]) {
    if (!out) return false;
    if (!std::isfinite(radians)) return false;
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    if (!std::isfinite(c) || !std::isfinite(s)) return false;
    for (int i = 0; i < 16; ++i) out[i] = 0.0;
    out[0] = c;
    out[1] = -s;
    out[4] = s;
    out[5] = c;
    out[10] = 1.0;
    out[15] = 1.0;
    return true;
}

bool mat4_transform_point(const double m[16], const double p[3], double out[3]) {
    if (!m || !p || !out) return false;
    if (!finite3(p)) return false;
    double tmp[3];
    for (int r = 0; r < 3; ++r) {
        tmp[r] = m[r * 4 + 0] * p[0] + m[r * 4 + 1] * p[1] +
                 m[r * 4 + 2] * p[2] + m[r * 4 + 3];
        if (!std::isfinite(tmp[r])) return false;
    }
    for (int i = 0; i < 3; ++i) out[i] = tmp[i];
    return true;
}

bool valid_clear_color(const ClearColor& c) {
    return std::isfinite(c.r) && std::isfinite(c.g) && std::isfinite(c.b) &&
           std::isfinite(c.a) && c.r >= 0.0 && c.r <= 1.0 && c.g >= 0.0 &&
           c.g <= 1.0 && c.b >= 0.0 && c.b <= 1.0 && c.a >= 0.0 && c.a <= 1.0;
}

bool build_cube_mesh(double size, CubeMesh* out) {
    if (!out) return false;
    out->valid = false;
    if (!(size > 0.0) || !std::isfinite(size)) return false;
    const double h = size / 2.0;
    // Corners: x/y/z each -h or +h, in binary order.
    const double corners[8][3] = {
        {-h, -h, -h}, {h, -h, -h}, {h, h, -h}, {-h, h, -h},
        {-h, -h, h},  {h, -h, h},  {h, h, h},  {-h, h, h},
    };
    // Two triangles per face, wound so the cross product of the
    // first two edges points OUTWARD (verified by the harness:
    // every face normal must dot positive with its face centre).
    //   -X: 0,7,3  0,4,7     +X: 1,2,6  1,6,5
    //   -Y: 0,1,5  0,5,4     +Y: 3,6,2  3,7,6
    //   -Z: 0,2,1  0,3,2     +Z: 4,5,6  4,6,7
    const uint32_t indices[36] = {
        0, 7, 3, 0, 4, 7,  // -X
        1, 2, 6, 1, 6, 5,  // +X
        0, 1, 5, 0, 5, 4,  // -Y
        3, 6, 2, 3, 7, 6,  // +Y
        0, 2, 1, 0, 3, 2,  // -Z
        4, 5, 6, 4, 6, 7,  // +Z
    };
    for (int i = 0; i < 8; ++i)
        for (int j = 0; j < 3; ++j) out->vertices[i][j] = corners[i][j];
    for (int i = 0; i < 36; ++i) out->indices[i] = indices[i];
    // One normal per triangle, from the winding — never hardcoded,
    // so a wrong winding shows up as a wrong normal, not a silent
    // lie. A degenerate (zero-area) triangle is a build failure.
    for (int t = 0; t < 12; ++t) {
        const double* a = corners[indices[t * 3 + 0]];
        const double* b = corners[indices[t * 3 + 1]];
        const double* c = corners[indices[t * 3 + 2]];
        const double e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const double e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        double n[3];
        cross3(e1, e2, n);
        const double len =
            std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (!(len > 0.0) || !std::isfinite(len)) return false;
        for (int j = 0; j < 3; ++j) out->face_normals[t][j] = n[j] / len;
    }
    out->size = size;
    out->valid = true;
    return true;
}

bool valid_scene_config(const SceneConfig& scene) {
    if (!valid_clear_color(scene.clear_left)) return false;
    if (!valid_clear_color(scene.clear_right)) return false;
    if (!finite3(scene.cube_centre)) return false;
    if (!(scene.cube_size > 0.0) || !std::isfinite(scene.cube_size)) return false;
    if (!finite_colour3(scene.cube_colour)) return false;
    for (int i = 0; i < 3; ++i) {
        if (scene.cube_colour[i] < 0.0 || scene.cube_colour[i] > 1.0)
            return false;
    }
    if (!std::isfinite(scene.spin_degrees_per_frame) ||
        scene.spin_degrees_per_frame < 0.0)
        return false;
    return true;
}

bool cube_model_matrix(const SceneConfig& scene, uint64_t frame_index,
                       double out[16]) {
    if (!out) return false;
    if (!valid_scene_config(scene)) return false;
    // One degree per frame at the default spin: a full turn every
    // 360 frames. The angle wraps naturally through sin/cos, so
    // frame_index never needs a modulo — the same frame always
    // builds the same cube, for any frame count.
    const double angle_rad = static_cast<double>(frame_index) *
                             scene.spin_degrees_per_frame * 3.141592653589793 /
                             180.0;
    double rot[16], trans[16];
    if (!mat4_rotation_z(angle_rad, rot)) return false;
    if (!mat4_translation(scene.cube_centre[0], scene.cube_centre[1],
                          scene.cube_centre[2], trans))
        return false;
    // Model = translate * rotate: spin in place, then place.
    return mat4_multiply(trans, rot, out);
}

bool build_eye_scene(const EyeFrame& frame, int eye, const SceneConfig& scene,
                     uint64_t frame_index, EyeScene* out) {
    if (!out) return false;
    out->valid = false;
    if (!frame.valid) return false;
    if (eye != 0 && eye != 1) return false;
    if (!valid_scene_config(scene)) return false;
    EyeScene built;
    built.eye = eye;
    built.clear = eye == 0 ? scene.clear_left : scene.clear_right;
    // view-projection = projection * view (view first, then project).
    if (!mat4_multiply(frame.projection, frame.view, built.view_projection))
        return false;
    if (!cube_model_matrix(scene, frame_index, built.cube.model)) return false;
    for (int i = 0; i < 3; ++i) built.cube.colour[i] = scene.cube_colour[i];
    built.valid = true;
    *out = built;
    return true;
}

bool RecordingRenderer::begin_eye(int eye, const ClearColor& clear) {
    if (in_eye_) {
        last_error_ = "begin_eye called while an eye is open";
        return false;
    }
    if (eye != 0 && eye != 1) {
        last_error_ = "begin_eye called with a bad eye index";
        return false;
    }
    if (!valid_clear_color(clear)) {
        last_error_ = "begin_eye called with an invalid clear colour";
        return false;
    }
    RecordedEye recorded;
    recorded.eye = eye;
    recorded.clear = clear;
    eyes_.push_back(recorded);
    in_eye_ = true;
    return true;
}

bool RecordingRenderer::draw_cube(const double model[16],
                                  const double colour[3]) {
    if (!in_eye_) {
        last_error_ = "draw_cube called outside an eye";
        return false;
    }
    if (!model || !colour) {
        last_error_ = "draw_cube called with a NULL argument";
        return false;
    }
    if (!finite_colour3(colour)) {
        last_error_ = "draw_cube called with a non-finite colour";
        return false;
    }
    CubeDraw draw;
    for (int i = 0; i < 16; ++i) {
        if (!std::isfinite(model[i])) {
            last_error_ = "draw_cube called with a non-finite model matrix";
            return false;
        }
        draw.model[i] = model[i];
    }
    for (int i = 0; i < 3; ++i) {
        if (colour[i] < 0.0 || colour[i] > 1.0) {
            last_error_ = "draw_cube called with an out-of-range colour";
            return false;
        }
        draw.colour[i] = colour[i];
    }
    eyes_.back().cubes.push_back(draw);
    return true;
}

bool RecordingRenderer::end_eye() {
    if (!in_eye_) {
        last_error_ = "end_eye called with no eye open";
        return false;
    }
    in_eye_ = false;
    return true;
}

void RecordingRenderer::reset() {
    eyes_.clear();
    in_eye_ = false;
    last_error_.clear();
}

bool render_stereo_frame(SceneRenderer* renderer, const EyeFrame& left,
                         const EyeFrame& right, const SceneConfig& scene,
                         uint64_t frame_index) {
    if (!renderer) return false;
    if (!left.valid || !right.valid) return false;
    if (!valid_scene_config(scene)) return false;
    const EyeFrame* frames[2] = {&left, &right};
    for (int eye = 0; eye < 2; ++eye) {
        EyeScene eye_scene;
        if (!build_eye_scene(*frames[eye], eye, scene, frame_index, &eye_scene))
            return false;
        if (!renderer->begin_eye(eye, eye_scene.clear)) return false;
        if (!renderer->draw_cube(eye_scene.cube.model, eye_scene.cube.colour)) {
            // The eye was opened but the draw failed: close it so a
            // recording renderer (or a real one) is left in a sane
            // state for the frame-loop abort path.
            renderer->end_eye();
            return false;
        }
        if (!renderer->end_eye()) return false;
    }
    return true;
}

}  // namespace lpoculus
