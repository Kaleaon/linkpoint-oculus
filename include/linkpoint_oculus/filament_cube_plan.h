// filament_cube_plan.h — M19.27: cube content for the
// Filament scene, planned without Filament headers.
//
// The M2 spike cube (xr_scene.h: 50 cm, flat orange,
// 1.5 m ahead at eye height, slow yaw) joins the M19.24
// coloured-background scene now that depth exists
// (M19.26). This pure half pins everything creation
// takes, verified against the pinned Filament 1.81
// headers + matc (tools-linux):
//
//   * Geometry: CubeMesh expanded to 24 vertices (4 per
//     face) so each face carries one flat-shaded vertex
//     colour — face shade = ambient + diffuse *
//     max(0, normal . light) in SL space, baked into the
//     colour attribute; the unlit material
//     (materials/cube.mat, compiled by matc at build
//     time, embedded) multiplies uColor by getColor().
//     Positions are converted SL z-up -> OpenXR/Filament
//     y-up at plan time: (x, y, z) -> (-y, z, -x)
//     (SL +x forward -> -z, +z up -> +y, +y left -> -x;
//     determinant +1, winding/outward faces preserved).
//     Interleaved position float3 + colour float4,
//     stride 28; 36 uint32 indices, 12 triangles.
//   * World matrix per frame: R_sl_to_xr * cube_model
//     (xr_scene, row-major) transposed to Filament
//     column-major for TransformManager::setTransform.
//     Frame 0 centre lands at (0, 1.7, -1.5): eye
//     height, 1.5 m ahead of the located head pose.
//   * Creation order: material package -> material
//     instance (uColor = cube colour) -> vertex buffer
//     -> index buffer -> entity + transform ->
//     renderable (1 primitive, bounding box = cube
//     half extent, cast/receive shadows off) ->
//     scene->addEntity. Teardown is the reverse, before
//     Skybox/Scene/Renderer die (scene plan order).
//
// Blockers name an invalid SceneConfig / cube mesh and
// a missing/empty material package; nothing is guessed.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; cube creation/rendering is not exercised
// without a runtime answering.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_scene.h"

namespace lpoculus {

constexpr size_t kFilamentCubeVertexCount = 24;
constexpr size_t kFilamentCubeIndexCount = 36;
constexpr uint32_t kFilamentCubeVertexStride = 28;
// Flat-shading bake: shade = ambient + diffuse*max(0,ndl).
constexpr double kFilamentCubeAmbient = 0.35;
constexpr double kFilamentCubeDiffuse = 0.65;
// Fixed SL-space light direction (unit, from upper
// front-left); deterministic so harness pins shades.
constexpr double kFilamentCubeLightSl[3] = {
    -0.5773502691896258, 0.5773502691896258,
    0.5773502691896258};

struct FilamentCubeVertex {
    float position[3] = {};
    float color[4] = {};
};
static_assert(sizeof(FilamentCubeVertex) ==
                  kFilamentCubeVertexStride,
              "cube vertex is interleaved pos3+color4");

enum class FilamentCubeCreateStep {
    kCreateMaterial,
    kCreateMaterialInstance,
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentCubeTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
    kDestroyMaterialInstance,
    kDestroyMaterial,
};

struct FilamentCubePlan {
    std::array<FilamentCubeVertex, kFilamentCubeVertexCount>
        vertices{};
    std::array<uint32_t, kFilamentCubeIndexCount> indices{};
    // Material instance uColor (cube colour, alpha 1);
    // vertex colours carry only the face shade.
    double u_color[4] = {1.0, 1.0, 1.0, 1.0};
    double half_extent = 0.0;
    std::vector<FilamentCubeCreateStep> creation_order;
    std::vector<FilamentCubeTeardownStep> teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

// Builds the plan from the spike SceneConfig and the
// embedded material package size (0 = package missing,
// blocks by name). Geometry is filled only when ready.
FilamentCubePlan build_filament_cube_plan(
    const SceneConfig& scene, size_t material_package_size);

// SL z-up -> OpenXR/Filament y-up point conversion:
// (x, y, z) -> (-y, z, -x). False on null/non-finite.
bool sl_point_to_xr(const double sl[3], double xr[3]);

// Column-major world matrix for TransformManager at
// this frame (R_sl_to_xr * cube_model_matrix, stored
// column-major). False on invalid config/null.
bool filament_cube_world_matrix(const SceneConfig& scene,
                                uint64_t frame_index,
                                double out_column_major[16]);

std::string filament_cube_plan_summary(
    const FilamentCubePlan& plan);

}  // namespace lpoculus
