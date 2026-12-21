// filament_ground_grid_plan.cpp — see
// filament_ground_grid_plan.h.
// Pure logic: no Filament/OpenXR calls.
#include "linkpoint_oculus/filament_ground_grid_plan.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {
namespace {

// Fixed 2-decimal formatting for the summary.
std::string format_fixed2(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    std::string out = buffer;
    if (out == "-0.00") out = "0.00";
    return out;
}

bool finite_positive(double value) {
    return std::isfinite(value) && value > 0.0;
}

// One flat quad for a line: `along_x` lines run the
// full extent in x at fixed z = offset; the rest run
// in z at fixed x = offset. Vertex order winds the
// top face CCW from above (+y normal) both ways.
void append_line(FilamentGroundGridPlan& plan,
                 bool along_x, double offset,
                 double half_width,
                 const double color[4]) {
    const double extent = plan.params.extent_m;
    const double height = plan.params.height_m;
    const uint32_t base =
        static_cast<uint32_t>(plan.vertices.size());
    // Corners in (along, across) line coordinates,
    // CCW from above: (-e, -hw) -> (-e, +hw) ->
    // (e, +hw) -> (e, -hw). An x-line maps along->x,
    // across->z; a z-line maps along->z and mirrors
    // across into x, so cross(b-a, c-a).y > 0 holds
    // for both directions.
    const double along[4] = {-extent, -extent, extent,
                             extent};
    const double across[4] = {-half_width, half_width,
                              half_width, -half_width};
    for (int corner = 0; corner < 4; ++corner) {
        FilamentCubeVertex vertex;
        vertex.position[0] = static_cast<float>(
            along_x ? along[corner]
                    : offset - across[corner]);
        vertex.position[1] =
            static_cast<float>(height);
        vertex.position[2] = static_cast<float>(
            along_x ? offset + across[corner]
                    : along[corner]);
        for (int axis = 0; axis < 4; ++axis)
            vertex.color[axis] =
                static_cast<float>(color[axis]);
        plan.vertices.push_back(vertex);
    }
    const uint32_t indices[6] = {base,     base + 1,
                                 base + 2, base,
                                 base + 2, base + 3};
    plan.indices.insert(plan.indices.end(), indices,
                        indices + 6);
}

}  // namespace

FilamentGroundGridPlan build_filament_ground_grid_plan(
    size_t material_package_size,
    const FilamentGroundGridParams& params) {
    FilamentGroundGridPlan plan;
    plan.params = params;
    plan.creation_order = {
        FilamentGroundGridCreateStep::kCreateVertexBuffer,
        FilamentGroundGridCreateStep::kCreateIndexBuffer,
        FilamentGroundGridCreateStep::kCreateInstance,
        FilamentGroundGridCreateStep::
            kCreateEntityTransform,
        FilamentGroundGridCreateStep::kCreateRenderable,
        FilamentGroundGridCreateStep::kAddToScene};
    plan.teardown_order = {
        FilamentGroundGridTeardownStep::kRemoveFromScene,
        FilamentGroundGridTeardownStep::
            kDestroyRenderable,
        FilamentGroundGridTeardownStep::
            kDestroyTransformEntity,
        FilamentGroundGridTeardownStep::kDestroyInstance,
        FilamentGroundGridTeardownStep::
            kDestroyIndexBuffer,
        FilamentGroundGridTeardownStep::
            kDestroyVertexBuffer};
    if (material_package_size == 0) {
        plan.blockers.push_back(
            "cube material package is empty (matc output "
            "not embedded); the ground grid shares that "
            "material and cannot be created");
        return plan;
    }
    if (!finite_positive(params.extent_m) ||
        !finite_positive(params.spacing_m)) {
        plan.blockers.push_back(
            "ground grid extent/spacing must be finite "
            "and positive");
        return plan;
    }
    const double steps = params.extent_m / params.spacing_m;
    const double whole_steps = std::round(steps);
    if (whole_steps < 1.0 ||
        std::fabs(steps - whole_steps) > 1e-9) {
        plan.blockers.push_back(
            "ground grid extent is not a whole number "
            "of spacings; the outer lines would not "
            "land on the extent");
        return plan;
    }
    if (!finite_positive(params.line_half_width_m) ||
        !finite_positive(params.axis_half_width_m) ||
        params.line_half_width_m * 2.0 >=
            params.spacing_m ||
        params.axis_half_width_m * 2.0 >=
            params.spacing_m) {
        plan.blockers.push_back(
            "ground grid line width must be finite, "
            "positive, and narrower than the spacing");
        return plan;
    }
    if (!std::isfinite(params.height_m) ||
        params.height_m < 0.0) {
        plan.blockers.push_back(
            "ground grid height must be finite and not "
            "below the ground plane");
        return plan;
    }
    const size_t half_lines =
        static_cast<size_t>(whole_steps);
    plan.lines_per_direction = half_lines * 2 + 1;
    // X-running lines first (z = offset; offset 0 is
    // the red x axis), then z-running (x = offset;
    // offset 0 is the blue z axis).
    for (int direction = 0; direction < 2; ++direction) {
        for (size_t line = 0;
             line < plan.lines_per_direction; ++line) {
            const double offset =
                (static_cast<double>(line) -
                 static_cast<double>(half_lines)) *
                params.spacing_m;
            const bool axis = offset == 0.0;
            append_line(
                plan, direction == 0, offset,
                axis ? params.axis_half_width_m
                     : params.line_half_width_m,
                axis ? (direction == 0
                            ? kFilamentGroundGridXAxisColor
                            : kFilamentGroundGridZAxisColor)
                     : kFilamentGroundGridLineColor);
        }
    }
    plan.bounding_center[1] = params.height_m;
    plan.bounding_half_extent[0] = params.extent_m;
    plan.bounding_half_extent[1] = 0.01;
    plan.bounding_half_extent[2] = params.extent_m;
    return plan;
}

std::string filament_ground_grid_plan_summary(
    const FilamentGroundGridPlan& plan) {
    if (!plan.ready()) {
        return "Filament ground-grid plan blocked: " +
               plan.blockers[0] +
               (plan.blockers.size() > 1
                    ? " (+" +
                          std::to_string(
                              plan.blockers.size() - 1) +
                          " more)"
                    : "");
    }
    return "Filament ground-grid plan ready: " +
           std::to_string(plan.line_count()) +
           " lines, " +
           format_fixed2(plan.params.spacing_m) +
           " m spacing over +/-" +
           format_fixed2(plan.params.extent_m) +
           " m, shared cube material, in scene";
}

}  // namespace lpoculus
