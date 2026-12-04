// xr_scene.h — M2 coloured scene, both eyes.
//
// The next M2 chunk after the swapchain spike: the scene itself —
// one clear colour per eye, then a flat-shaded cube, driven by the
// landed FrameLoop + EyeFrame. This header is the half that IS
// provable on the Linux dev VM: the runtime-independent scene
// description the shell must get right before any pixels exist:
//   * per-eye clear colours (deliberately DIFFERENT left/right in
//     the spike defaults, so a swapped-eyes bug is visible on the
//     headset; the production scene will use one clear colour);
//   * a flat-shaded cube mesh: 8 corners, 12 triangles, per-face
//     normals computed from the winding (never hardcoded), outward
//     winding enforced — the harness fails if a face points in;
//   * the per-eye scene assembly: view-projection from the EyeFrame
//     (xr_math seam), model matrix for the cube (placed ahead of
//     the head, slow deterministic yaw from the frame index so the
//     harness can pin it), one cube draw per eye;
//   * the renderer seam: SceneRenderer is the interface the
//     Filament leg implements on Windows (path A or B from
//     docs/M2-SPIKE.md — still to be chosen against the 1.81
//     headers). RecordingRenderer is the test double that records
//     exactly what a renderer would be asked to draw, so the
//     harness can pin the per-eye draw sequence with no Filament.
// Nothing here calls OpenXR or Filament; the SDK build wires
// render_stereo_frame() between wait_image and release_image.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves the real draw calls.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
// Identity head orientation looks along +X with up +Z.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_math.h"
#include "linkpoint_oculus/xr_swapchain.h"

namespace lpoculus {

// --- 4x4 matrix helpers (row-major double[16], column vector) -----
// out = a * b: applying b first, then a. Identity * M == M.
// All refuse NULL out / non-finite input, never a crash.
bool mat4_multiply(const double a[16], const double b[16], double out[16]);
bool mat4_translation(double x, double y, double z, double out[16]);
bool mat4_rotation_z(double radians, double out[16]);
// Plain affine transform of a point (w = 1, no perspective divide).
bool mat4_transform_point(const double m[16], const double p[3], double out[3]);

// --- Clear colour ---------------------------------------------------
// Components are linear 0..1; alpha 1 is opaque. A NaN or
// out-of-range component is invalid — a clear colour must never
// be guessed at.
struct ClearColor {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
    double a = 1.0;
};

bool valid_clear_color(const ClearColor& c);

// --- The cube -------------------------------------------------------
// Unit-cube mesh centred on the origin, edge length `size`.
// 8 corner vertices, 36 indices (12 triangles, 2 per face),
// face_normals[i] is the unit normal of triangle i, computed from
// the winding — flat shading means one normal per FACE, not per
// vertex. build_cube_mesh refuses size <= 0 / non-finite / NULL.
struct CubeMesh {
    double vertices[8][3] = {};
    uint32_t indices[36] = {};
    double face_normals[12][3] = {};
    double size = 0.0;
    bool valid = false;
};

bool build_cube_mesh(double size, CubeMesh* out);

// --- Scene description ----------------------------------------------
// The spike scene: one cube, placed ahead of the head at eye
// height, turning slowly about the world Z axis (SL up) so motion
// is visible and the harness can pin the angle from the frame
// index. spin_degrees_per_frame is the yaw step per completed
// frame; 0 freezes the cube (legal — a still scene is still a
// scene). Negative spin is refused: the direction is fixed,
// the speed is the parameter.
struct SceneConfig {
    // Spike defaults are deliberately different per eye, so an
    // eye-swap shows up on the headset as the wrong background.
    ClearColor clear_left = {0.05, 0.35, 0.45, 1.0};   // deep teal
    ClearColor clear_right = {0.55, 0.35, 0.05, 1.0};  // warm amber
    double cube_centre[3] = {1.5, 0.0, 1.7};  // 1.5 m ahead, eye height
    double cube_size = 0.5;                   // 50 cm edge
    double cube_colour[3] = {0.9, 0.45, 0.1};  // flat-shaded orange
    double spin_degrees_per_frame = 1.0;      // one degree per frame
};

bool valid_scene_config(const SceneConfig& scene);

// Model matrix for the cube at this frame: translate to
// cube_centre, then rotate about world Z by
// frame_index * spin_degrees_per_frame. Deterministic from the
// frame index alone — the same frame always builds the same cube.
bool cube_model_matrix(const SceneConfig& scene, uint64_t frame_index,
                       double out[16]);

// --- Per-eye scene ---------------------------------------------------
// Everything one eye needs to render one frame: its clear colour,
// the view-projection matrix (projection * view from the EyeFrame),
// and the single cube draw (model matrix + flat-shaded colour).
// The mesh itself is shared (build_cube_mesh) and is not copied
// per eye — the draw carries the matrix, the mesh carries the
// geometry.
struct CubeDraw {
    double model[16] = {};
    double colour[3] = {0.9, 0.45, 0.1};
};

struct EyeScene {
    int eye = -1;
    ClearColor clear{};
    double view_projection[16] = {};
    CubeDraw cube;
    bool valid = false;
};

// Builds one eye's scene. Refuses an invalid EyeFrame, a bad eye
// (not 0/1), an invalid SceneConfig, or NULL out — and marks the
// output invalid on failure, never half-built.
bool build_eye_scene(const EyeFrame& frame, int eye, const SceneConfig& scene,
                     uint64_t frame_index, EyeScene* out);

// --- Renderer seam ---------------------------------------------------
// The interface the Filament leg implements on Windows. The shell
// calls begin_eye -> draw_cube (once per object) -> end_eye for
// each eye, in eye order (left, then right). A call out of order
// returns false and the implementation must change nothing.
// Nothing here knows about VkImage, Filament, or the swapchain —
// that is the Windows leg's job; this seam is what it renders
// through.
class SceneRenderer {
public:
    virtual ~SceneRenderer() = default;
    virtual bool begin_eye(int eye, const ClearColor& clear) = 0;
    virtual bool draw_cube(const double model[16], const double colour[3]) = 0;
    virtual bool end_eye() = 0;
};

// Test double: records exactly what the shell asked for, in order,
// enforcing the begin -> draw* -> end contract. The harness pins
// the per-eye draw sequence against this — no Filament, no pixels.
struct RecordedEye {
    int eye = -1;
    ClearColor clear{};
    std::vector<CubeDraw> cubes;
};

class RecordingRenderer : public SceneRenderer {
public:
    bool begin_eye(int eye, const ClearColor& clear) override;
    bool draw_cube(const double model[16], const double colour[3]) override;
    bool end_eye() override;

    // Eyes rendered so far, in call order. Empty before any frame.
    const std::vector<RecordedEye>& eyes() const { return eyes_; }
    const std::string& last_error() const { return last_error_; }
    void reset();

private:
    std::vector<RecordedEye> eyes_;
    bool in_eye_ = false;
    std::string last_error_;
};

// Renders one stereo frame through the seam: left eye, then right
// eye, each with its own EyeScene from build_eye_scene. Returns
// false (and stops) on the first failure — the caller (the frame
// loop's render leg) aborts the frame. NULL renderer / invalid
// frames / invalid config are false, never a crash.
bool render_stereo_frame(SceneRenderer* renderer, const EyeFrame& left,
                         const EyeFrame& right, const SceneConfig& scene,
                         uint64_t frame_index);

}  // namespace lpoculus
