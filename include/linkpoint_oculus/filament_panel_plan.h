// filament_panel_plan.h — M19.36: laser-pointer
// panel interaction for the Filament scene, planned
// without Filament headers. The M19.35 aim rays get
// something to point at: ONE world-fixed quad panel
// in XR reference space, and the existing M3
// UiPointer (xr_ui.h) per hand doing the hit-test +
// hover/press/click state machine — nothing here
// reimplements hit-testing.
//
// Space decisions, stated once and harness-pinned:
//   * The panel is content, like the cube: world-
//     fixed at XR centre (-1.2, 1.5, -2.0), 0.9 x
//     0.6 m, axis-aligned facing +z toward the user
//     (clear of the spike cube at ~(0, 1.7, -1.5)).
//     Local geometry is centred on the origin in the
//     z=0 plane (x = width, y = height); the world
//     matrix is column-major translation only — the
//     centre lives in the matrix, never baked into
//     the vertices. Front face is CCW seen from +z
//     (the shared material's default back-face
//     culling), so the panel is single-sided: walk
//     behind it and it is gone, by design.
//   * Interaction runs in SL space, where UiPointer
//     lives. The XR panel converts to a UiPanel via
//     the inverse of the cube/ray SL->XR map
//     (x,y,z) -> (-y,z,-x), i.e. XR->SL
//     (x,y,z) -> (-z,-x,y): centre (2.0, 1.2, 1.5).
//     Orientation quaternion (0,0,1,0) [x,y,z,w]
//     (180 deg about SL z) puts the panel's local
//     +X (its facing) along SL -X, which is XR +z
//     toward the user; local +Y (u, left-to-right)
//     lands along XR +x and local +Z (v, bottom-to-
//     top) along XR +y. Harness pins known rays:
//     XR origin -> panel centre is u=v=0.5, toward
//     the XR right edge u near 1, top edge v near 1.
//   * Each hand feeds its POST-OFFSET ray (the
//     FilamentRayHandPlan origin/direction M19.35
//     already carries) converted XR->SL, with the
//     trigger from that hand's kButtonTrigger bit in
//     the finished InputSession. Post-offset is
//     correct: the camera composes offset * located
//     (M19.31), the ray rides the same offset, and
//     the panel is world-fixed — all three in one
//     world frame. A hidden ray (absent/invalid aim)
//     goes through UiPointer::update_no_ray(trigger)
//     so hover clears and no click is invented; a
//     non-converted frame is update_no_ray(false)
//     for both hands.
//   * Panel colour state: pressed (a press is
//     outstanding on the panel from either hand,
//     tracked from UiPointer events until its
//     release) beats hover (either hand's ray on
//     the panel) beats idle. The scene sets the
//     instance uColor from this state before the
//     eyes render; vertex colours are white, shared
//     cube material, own instance — as the rays.
//
// M19.37 panel content: three toggle buttons on the
// panel front (z = +0.01, toward the user), columns
// left-to-right: cube spin, aim rays, cube visible —
// all default ON, each click on a button flips its
// toggle and the frame leg applies it (spin freezes
// at its angle, rays hide while the pointer still
// works, cube leaves/joins the scene). A click in a
// gap between buttons (or above/below them) is a
// panel click that toggles nothing, by design.
// Button colour: per-button hue (teal/amber/orange),
// full when on, dark when off, brightened on hover,
// green while pressed.
//
// M19.38 panel text: SPIN / RAYS / CUBE labels on
// the buttons plus a LINKPOINT title in the strip
// above them, drawn as geometry from a built-in
// 5x7 bitmap font (no font asset, no download):
// one quad per lit pixel, all four strings merged
// into ONE vertex/index buffer + entity sharing the
// cube material (white uColor; vertex colour carries
// dark-on-button / white-on-panel). Vertices are
// panel-local (x/y about the panel centre, labels
// 5 mm in front of the button faces, title at the
// button-front depth on the panel face); the world
// matrix is the panel translation. Created last,
// torn down first (before buttons/panel/material).
// Only the letters the four strings need exist
// (plus W for the M19.46 compass letters and the
// digits 0/1/2/4/6/8 for the M19.52 distance
// labels); anything else is refused by name of
// the helpers below (no silent blank glyphs).
//
// The panel entity is created IN the scene at scene
// create (always visible, idle colour); teardown
// removes/destroys it before the cube material dies
// (its instance borrows that material — order like
// the rays). Refusals/blockers name the empty
// material package, as filament_ray_plan.
// UNVERIFIED-ON-HEADSET / UNVERIFIED-AGAINST-REAL-DLL
// stand; panel rendering and hover feel are not
// exercised without a runtime answering.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "linkpoint_oculus/filament_cube_plan.h"
#include "linkpoint_oculus/filament_ray_plan.h"
#include "linkpoint_oculus/xr_input.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// Panel placement (XR reference space, metres) and
// size. Id 0 is the one panel both pointers carry.
constexpr int kFilamentPanelId = 0;
constexpr double kFilamentPanelCenterXr[3] = {-1.2, 1.5,
                                              -2.0};
constexpr double kFilamentPanelWidthM = 0.9;
constexpr double kFilamentPanelHeightM = 0.6;

constexpr size_t kFilamentPanelVertexCount = 4;
constexpr size_t kFilamentPanelIndexCount = 6;

// Colour state, in u_colors index order. Idle slate,
// hover violet-blue, pressed green — distinct from
// each other, the orange cube, and both ray colours.
enum class FilamentPanelState {
    kIdle = 0,
    kHover = 1,
    kPressed = 2,
};

constexpr double kFilamentPanelIdleColor[4] = {0.25, 0.30,
                                               0.38, 1.0};
constexpr double kFilamentPanelHoverColor[4] = {0.35, 0.45,
                                                0.95, 1.0};
constexpr double kFilamentPanelPressedColor[4] = {
    0.25, 0.85, 0.40, 1.0};

// M19.37 buttons, left to right. Geometry: one
// centred quad (0.24 x 0.36 m) instanced three
// times; centres at panel-local x -0.3/0/+0.3,
// y 0, z +0.01 in front of the panel face.
enum class FilamentPanelButton {
    kCubeSpin = 0,
    kAimRays = 1,
    kCubeVisible = 2,
};
constexpr size_t kFilamentPanelButtonCount = 3;
constexpr double kFilamentPanelButtonWidthM = 0.24;
constexpr double kFilamentPanelButtonHeightM = 0.36;
constexpr double kFilamentPanelButtonCenterXM[3] = {
    -0.3, 0.0, 0.3};
constexpr double kFilamentPanelButtonFrontZM = 0.01;
// On-state hues: teal spin, amber rays, orange cube.
constexpr double kFilamentPanelButtonOnColors[3][4] = {
    {0.10, 0.75, 0.70, 1.0},
    {0.95, 0.65, 0.15, 1.0},
    {0.95, 0.40, 0.15, 1.0}};

const char* filament_panel_button_name(
    FilamentPanelButton button);

// M19.38 text. Labels follow the button columns;
// sizes derive from the button/panel geometry: a
// 4-letter label is 23 pixel-units wide (5 + 1
// spacing per letter, no trailing space), so the
// 9 mm pixel spans 0.207 m inside the 0.24 m button
// and 0.063 m tall; the 9-letter title (53 units)
// at 7.5 mm spans 0.3975 m, centred in the strip
// between the button tops and the panel top.
constexpr const char* kFilamentPanelButtonLabels
    [kFilamentPanelButtonCount] = {"SPIN", "RAYS",
                                   "CUBE"};
constexpr const char* kFilamentPanelTitle = "LINKPOINT";
constexpr double kFilamentPanelLabelPixelM = 0.009;
constexpr double kFilamentPanelTitlePixelM = 0.0075;
constexpr double kFilamentPanelLabelFrontZM =
    kFilamentPanelButtonFrontZM + 0.005;
constexpr double kFilamentPanelTitleCenterYM =
    (kFilamentPanelButtonHeightM / 2 +
     kFilamentPanelHeightM / 2) /
    2;
// Vertex shades (uColor stays white): near-black on
// the bright button hues, white title on the slate.
constexpr double kFilamentPanelLabelShade = 0.05;
constexpr double kFilamentPanelTitleShade = 1.0;

// Built-in 5x7 glyphs: col 0..4 left-to-right, row
// 0..6 top-to-bottom. False for unsupported letters
// and out-of-range col/row.
bool filament_panel_glyph_pixel(char letter, int col,
                                int row);
bool filament_panel_glyph_supported(char letter);
// Lit-pixel (quad) count for a string, or -1 when
// null/empty/any letter unsupported.
int filament_panel_text_quad_count(const char* text);
// Button under panel u/v, or -1 in a gap / above /
// below / non-finite. u/v are UiHit coordinates.
int filament_panel_button_at(double u, double v);
// One button's uColor this frame into out[4]:
// pressed green beats hover-brightened beats
// on-hue / dark-off.
void filament_panel_button_color(
    FilamentPanelButton button, bool on, bool hovered,
    bool pressed, double out[4]);

const char* filament_panel_state_name(
    FilamentPanelState state);

// The state's uColor (one of the constants above).
const double* filament_panel_state_color(
    FilamentPanelState state);

enum class FilamentPanelCreateStep {
    kCreateVertexBuffer,
    kCreateIndexBuffer,
    kCreateInstance,
    kCreateEntityTransform,
    kCreateRenderable,
    kAddToScene,
};

enum class FilamentPanelTeardownStep {
    kRemoveFromScene,
    kDestroyRenderable,
    kDestroyTransformEntity,
    kDestroyInstance,
    kDestroyIndexBuffer,
    kDestroyVertexBuffer,
};

// Static creation plan: centred quad geometry (same
// interleaved pos3+colour4 layout as the cube/rays),
// per-state colours, translation-only world matrix,
// local bounding box (z half-extent is a culling
// margin — the quad itself is flat), and the
// creation/teardown orders the scene executes. The
// material is the cube's (shared); the plan blocks
// by name on an empty material package, because
// without it there is no material to instance.
struct FilamentPanelPlan {
    std::array<FilamentCubeVertex,
               kFilamentPanelVertexCount>
        vertices{};
    std::array<uint32_t, kFilamentPanelIndexCount>
        indices{};
    double u_colors[3][4] = {{0.25, 0.30, 0.38, 1.0},
                             {0.35, 0.45, 0.95, 1.0},
                             {0.25, 0.85, 0.40, 1.0}};
    double world_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                               0, 0, 1, 0, 0, 0, 0, 1};
    double bounding_center[3] = {0.0, 0.0, 0.0};
    double bounding_half_extent[3] = {0.45, 0.3, 0.001};
    // M19.37 buttons: shared centred quad buffers,
    // one world matrix (translation only) per button.
    std::array<FilamentCubeVertex,
               kFilamentPanelVertexCount>
        button_vertices{};
    std::array<uint32_t, kFilamentPanelIndexCount>
        button_indices{};
    double button_world_matrices
        [kFilamentPanelButtonCount][16] = {};
    double button_bounding_half_extent[3] = {0.12, 0.18,
                                             0.001};
    // M19.38 text: labels (button order) then title,
    // merged panel-local quads; counts let callers
    // (and the harness) slice per string.
    std::vector<FilamentCubeVertex> text_vertices;
    std::vector<uint32_t> text_indices;
    size_t label_quad_counts[kFilamentPanelButtonCount] =
        {0, 0, 0};
    size_t title_quad_count = 0;
    double text_world_matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                                    0, 0, 1, 0, 0, 0, 0, 1};
    double text_bounding_half_extent[3] = {0.45, 0.3,
                                           0.02};
    std::vector<FilamentPanelCreateStep> creation_order;
    std::vector<FilamentPanelTeardownStep> teardown_order;
    std::vector<std::string> blockers;

    bool ready() const { return blockers.empty(); }
};

FilamentPanelPlan build_filament_panel_plan(
    size_t material_package_size);

std::string filament_panel_plan_summary(
    const FilamentPanelPlan& plan);

// XR -> SL point/direction conversion, the inverse
// of sl_point_to_xr: (x,y,z) -> (-z,-x,y). False on
// null/non-finite.
bool xr_point_to_sl(const double xr[3], double sl[3]);

// The panel as the M3 UiPointer sees it (SL space):
// centre (2.0, 1.2, 1.5), orientation (0,0,1,0),
// 0.9 x 0.6 m. See the header space decisions.
UiPanel filament_panel_ui_panel();

// One frame's panel outcome: per-hand hover truth,
// press/click events that frame (either hand), and
// the colour state the scene should show. The frame
// leg counts hover/presses/clicks only on
// present-verified rendered frames (M19.35
// discipline) — this outcome is that frame's claim,
// held until the render proves it.
struct FilamentPanelFrameOutcome {
    bool hover[2] = {false, false};
    int presses = 0;
    int clicks = 0;
    FilamentPanelState state = FilamentPanelState::kIdle;
    // M19.37: button under each hand's hover (-1
    // none), button pressed by either hand (-1
    // none), button clicks this frame, the toggle
    // truth after them, and each button's uColor.
    int hover_button[2] = {-1, -1};
    int pressed_button = -1;
    int button_clicks[kFilamentPanelButtonCount] = {0, 0,
                                                    0};
    bool toggles[kFilamentPanelButtonCount] = {true, true,
                                               true};
    double button_colors[kFilamentPanelButtonCount][4] =
        {};
};

// Both hands' pointers against the one panel. Owns
// two UiPointers (panel added once at construction)
// and the per-hand press-outstanding truth the
// colour state needs (UiPointer exposes events, not
// its pressed flag — a press event sets it, the
// matching release event clears it).
class FilamentPanelInteraction {
public:
    FilamentPanelInteraction();

    // One converted frame: each hand's post-offset
    // ray (visible) converted XR->SL with its
    // kButtonTrigger bit, or update_no_ray(trigger)
    // when that hand's ray is hidden.
    FilamentPanelFrameOutcome update(
        const FilamentRayFramePlan& rays,
        const InputSession& input);

    // One non-converted frame: no input truth, so
    // both hands update_no_ray(false) — hover clears,
    // an outstanding press releases without a click.
    FilamentPanelFrameOutcome update_no_ray();

    FilamentPanelState state() const { return state_; }
    bool toggle(FilamentPanelButton button) const {
        return toggles_[static_cast<size_t>(button)];
    }
    // Current hover hit for a hand (panel_id -1 when
    // not hovering) — u/v for diagnostics/harness.
    const UiHit& hover(int hand) const {
        return pointers_[hand == kRightHand ? kRightHand
                                            : kLeftHand]
            .hover();
    }

private:
    FilamentPanelFrameOutcome collect();

    std::array<UiPointer, 2> pointers_;
    bool press_outstanding_[2] = {false, false};
    int pressed_button_[2] = {-1, -1};
    bool toggles_[kFilamentPanelButtonCount] = {true, true,
                                                true};
    FilamentPanelState state_ = FilamentPanelState::kIdle;
};

// One human line for an outcome, e.g. "panel hover
// left, state hover, buttons spin on, rays on, cube
// on", "panel not hovered, state idle, buttons spin
// off, rays on, cube on".
std::string filament_panel_outcome_summary(
    const FilamentPanelFrameOutcome& outcome);

}  // namespace lpoculus
