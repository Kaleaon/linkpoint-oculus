// filament_cube_plan.cpp — see filament_cube_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_cube_plan.h"

#include <algorithm>
#include <cmath>

namespace lpoculus {

bool sl_point_to_xr(const double sl[3], double xr[3]) {
    if (sl == nullptr || xr == nullptr) return false;
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(sl[i])) return false;
    }
    xr[0] = -sl[1];
    xr[1] = sl[2];
    xr[2] = -sl[0];
    return true;
}

FilamentCubePlan build_filament_cube_plan(
    const SceneConfig& scene, size_t material_package_size) {
    FilamentCubePlan plan;
    plan.creation_order = {
        FilamentCubeCreateStep::kCreateMaterial,
        FilamentCubeCreateStep::kCreateMaterialInstance,
        FilamentCubeCreateStep::kCreateVertexBuffer,
        FilamentCubeCreateStep::kCreateIndexBuffer,
        FilamentCubeCreateStep::kCreateEntityTransform,
        FilamentCubeCreateStep::kCreateRenderable,
        FilamentCubeCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentCubeTeardownStep::kRemoveFromScene,
        FilamentCubeTeardownStep::kDestroyRenderable,
        FilamentCubeTeardownStep::kDestroyTransformEntity,
        FilamentCubeTeardownStep::kDestroyIndexBuffer,
        FilamentCubeTeardownStep::kDestroyVertexBuffer,
        FilamentCubeTeardownStep::kDestroyMaterialInstance,
        FilamentCubeTeardownStep::kDestroyMaterial};
    if (!valid_scene_config(scene)) {
        plan.blockers.push_back(
            "spike SceneConfig is invalid (cube size/centre/"
            "colour/spin out of range)");
    }
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); cube cannot be created");
    }
    if (!plan.blockers.empty()) return plan;

    CubeMesh mesh;
    if (!build_cube_mesh(scene.cube_size, &mesh)) {
        plan.blockers.push_back(
            "cube mesh build refused the SceneConfig size");
        return plan;
    }
    plan.half_extent = scene.cube_size / 2.0;
    for (int i = 0; i < 3; ++i) plan.u_color[i] = scene.cube_colour[i];
    plan.u_color[3] = 1.0;

    // Expand 12 triangles to 24 vertices: each face's two
    // triangles share the face normal (mesh order is two
    // triangles per face), so vertices 4f..4f+3 are the
    // face corners in first-triangle + shared order and
    // indices stay two triangles per face.
    for (size_t face = 0; face < 6; ++face) {
        const double* normal = mesh.face_normals[face * 2];
        const double ndl = std::max(
            0.0, normal[0] * kFilamentCubeLightSl[0] +
                     normal[1] * kFilamentCubeLightSl[1] +
                     normal[2] * kFilamentCubeLightSl[2]);
        const float shade = static_cast<float>(
            kFilamentCubeAmbient + kFilamentCubeDiffuse * ndl);
        // Unique corners in first-appearance order across
        // the face's two triangles; indices remap through
        // the same table so winding is preserved exactly.
        uint32_t corners[4] = {};
        size_t corner_count = 0;
        for (size_t k = 0; k < 6; ++k) {
            const uint32_t index = mesh.indices[face * 6 + k];
            bool seen = false;
            for (size_t j = 0; j < corner_count; ++j) {
                if (corners[j] == index) seen = true;
            }
            if (!seen) corners[corner_count++] = index;
        }
        if (corner_count != 4) {
            plan.blockers.push_back(
                "cube face does not have 4 unique corners");
            return plan;
        }
        for (size_t corner = 0; corner < 4; ++corner) {
            FilamentCubeVertex& vertex =
                plan.vertices[face * 4 + corner];
            double xr[3];
            if (!sl_point_to_xr(mesh.vertices[corners[corner]],
                                xr)) {
                plan.blockers.push_back(
                    "cube corner is non-finite after SL->XR "
                    "conversion");
                return plan;
            }
            for (int axis = 0; axis < 3; ++axis) {
                vertex.position[axis] =
                    static_cast<float>(xr[axis]);
            }
            vertex.color[0] = shade;
            vertex.color[1] = shade;
            vertex.color[2] = shade;
            vertex.color[3] = 1.0f;
        }
        const uint32_t base = static_cast<uint32_t>(face * 4);
        for (size_t k = 0; k < 6; ++k) {
            const uint32_t index = mesh.indices[face * 6 + k];
            for (size_t j = 0; j < 4; ++j) {
                if (corners[j] == index) {
                    plan.indices[face * 6 + k] =
                        base + static_cast<uint32_t>(j);
                }
            }
        }
    }
    return plan;
}

bool filament_cube_world_matrix(const SceneConfig& scene,
                                uint64_t frame_index,
                                double out_column_major[16]) {
    if (out_column_major == nullptr) return false;
    double model_sl[16];
    if (!cube_model_matrix(scene, frame_index, model_sl)) {
        return false;
    }
    // R_sl_to_xr (row-major): rows are the XR axes in SL
    // coordinates: xr_x = -sl_y, xr_y = sl_z, xr_z = -sl_x.
    const double rotation[16] = {0, -1, 0, 0,  //
                                 0, 0, 1, 0,   //
                                 -1, 0, 0, 0,  //
                                 0, 0, 0, 1};
    double world_row_major[16];
    if (!mat4_multiply(rotation, model_sl, world_row_major)) {
        return false;
    }
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            out_column_major[col * 4 + row] =
                world_row_major[row * 4 + col];
        }
    }
    return true;
}

std::string filament_cube_plan_summary(
    const FilamentCubePlan& plan) {
    if (!plan.ready()) {
        return "Filament cube plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament cube plan ready: 24 vertices, 36 "
           "indices, flat-shaded vertex colours, unlit "
           "material, SL->XR world transform";
}

}  // namespace lpoculus
