// xr_onboarding.h — M7 first-run onboarding in VR.
//
// The M7.6 logic half: the first-run walkthrough in the headset,
// so a first-time wearer is not stranded at a desktop checkbox.
// It wires the two records that already exist — the M1
// TosAcceptance record (per-grid persisted ToS acceptance) and
// the M6 ComfortSettings defaults — into a four-step state
// machine on the M7.1 panel pattern (one UiPanel, rows the whole
// width, handle_ui_event() taking a UiPointer click straight off
// the aim ray, row_label() for the Filament leg):
//   * Welcome — "Continue" walks on, "Skip onboarding" closes
//     the flow without completing it (the wearer can be
//     onboarded later; needs_onboarding() stays true).
//   * Terms — "I accept the Terms of Service" records the
//     acceptance in the TosAcceptance record for this grid
//     (exactly the same record the mirror-window checkbox
//     writes, so the login gate then passes) and walks on;
//     "Back" returns to Welcome. The step is SKIPPED
//     automatically when the grid's ToS is already accepted —
//     the wearer is never asked to accept twice. The terms
//     themselves are shown by the Filament / Win32 leg from
//     terms_url() (terms_url(grid_key) — the M1 table); this
//     module carries no text of its own.
//   * Comfort — the three choices that matter before a first
//     session, as toggles on the live settings (turn mode,
//     locomotion, posture — the same wording as the M7.1
//     settings panel), then "Continue" to the last step and
//     "Back" to Terms (or Welcome when the Terms step was
//     skipped). A toggle forwards the settings' own event.
//   * Done — "Finish" writes the completion record
//     (onboarding_state.txt, one "done=1" line — the
//     DiagnosticsPrefs text-file pattern) and closes the
//     flow; needs_onboarding() is false from then on, across
//     restarts, until the file is deleted.
// The completion record is per-app, not per-grid: the
// walkthrough is a first-run thing. The ToS step is per-grid
// by the record it writes — switching grids (set_grid_key())
// restarts the flow at Welcome, and the Terms step reappears
// for a grid whose ToS is not accepted yet. The grid key is
// refused blank, like the ToS record refuses it.
//   * start() shows the flow (step Welcome, visible) and
//     refuses when the flow is already complete or invalid.
//   * refresh() recomputes the panel height from the live row
//     count and advances off the Terms step when the ToS was
//     accepted elsewhere (the mirror checkbox) while the flow
//     sat on it; it emits no events.
//   * handle_click() refuses a hidden or invalid flow, a
//     non-finite u/v, or a v outside [0, 1], leaving the
//     settings, the ToS record, and the completion file alone.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the TosAcceptance record and the settings
// are the app's, held as non-owning pointers. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panel, shows the terms text, and
// decides where the panel floats is Windows-gated; where the
// panel lives is Joe's call when work reaches it. Coordinates
// follow the xr_math seam: SL world, z-up, metres. The panel
// faces its local +X, u along +Y, v along +Z, like every
// UiPanel.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/tos_acceptance.h"
#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Walkthrough steps --------------------------------------------------
// Four steps, in order. The Terms step is skipped when the grid's
// ToS is already accepted; the other three always run.
enum class OnboardingStep : int {
    kWelcome = 0,
    kTerms = 1,
    kComfort = 2,
    kDone = 3,
};

// "welcome", "terms", "comfort", "done"; "unknown" for anything else.
const char* onboarding_step_name(OnboardingStep step);

// --- Flow events --------------------------------------------------------
// One click's events, in order. kStepChanged carries the new
// step's name and its index as the value; kTermsAccepted carries
// the grid key and 1; kSettingChanged is forwarded from the
// comfort settings (name + new value, as the settings panel
// forwards them); kSkipped and kCompleted carry an empty name
// and value 0.
enum class OnboardingEventKind : int {
    kStepChanged = 0,
    kTermsAccepted = 1,
    kSettingChanged = 2,
    kSkipped = 3,
    kCompleted = 4,
};

struct OnboardingEvent {
    OnboardingEventKind kind = OnboardingEventKind::kStepChanged;
    std::string name;
    double value = 0.0;
};

// --- Panel geometry -----------------------------------------------------
// One row is 0.1 m high; the panel is 0.9 m wide. The height is
// row_count() * kOnboardingRowHeightM, recomputed by refresh()
// from the live step — the Welcome step is 2 rows, the Terms
// step 2, the Comfort step 5, the Done step 1.
inline constexpr double kOnboardingRowHeightM = 0.1;
inline constexpr double kOnboardingWidthM = 0.9;

// A panel 0.9 m wide, centred 1.5 m in front of the origin at
// 1.6 m up, facing +X — the same reach and height as the
// settings and teleport panels. The height is filled in by
// refresh() from the live step (2 rows on Welcome). The caller
// may pass any valid UiPanel instead.
UiPanel default_onboarding_panel(int panel_id = 0);

// --- First-run onboarding flow ------------------------------------------
// Owns the walkthrough state, the panel geometry, and the
// visibility flag; the ToS record and the settings are the app's,
// held as non-owning pointers. events() returns this click's
// events after handle_click() / handle_ui_event(); a refused
// click leaves the settings, the ToS record, and the completion
// file alone and sets last_error. The flow is valid only when
// built on a non-null ToS record, non-null settings, a non-blank
// grid key, and a valid UiPanel; an invalid flow refuses every
// click and start().
class OnboardingFlow {
public:
    // `state_path` is where the completion record is persisted;
    // "" means in-memory only (no file is read or written). A
    // missing file starts incomplete; malformed lines are
    // skipped on load. Only the exact line "done=1" completes.
    OnboardingFlow(TosAcceptance* tos, ComfortSettings* settings,
                   const char* grid_key, std::string state_path = "");
    OnboardingFlow(TosAcceptance* tos, ComfortSettings* settings,
                   const char* grid_key, const UiPanel& panel,
                   std::string state_path = "");

    // True when the flow was built on a live ToS record, live
    // settings, a non-blank grid key, and a valid panel. False
    // flows refuse every click and start().
    bool is_valid() const { return valid_; }

    // True exactly while the walkthrough still has to run:
    // false once the completion record is written (across
    // restarts, when a state file is used). Skipping leaves
    // it true; accepting the ToS alone does not complete it.
    bool needs_onboarding() const { return !completed_; }
    bool completed() const { return completed_; }

    // Show the flow at the Welcome step. Refuses an invalid
    // flow or one that is already complete. Returns true when
    // the flow is now showing.
    bool start();

    // The current step; kWelcome before start().
    OnboardingStep step() const { return step_; }

    // The live row count for the current step: Welcome 2,
    // Terms 2, Comfort 5, Done 1. 0 when the flow is invalid.
    int row_count() const;

    // The row a v coordinate lands in, 0..row_count()-1 top
    // to bottom, or -1 for a non-finite v or one outside
    // [0, 1]. A click exactly on a row boundary belongs to
    // the row below it (the higher index) — the same
    // convention as the settings, logout, and teleport
    // panels.
    int row_at(double v) const;

    // The label for a row of the current step, "" for an
    // out-of-range row. The Comfort rows read the live
    // settings, so they change as the settings change.
    std::string row_label(int row) const;

    // Recompute the panel height from the live row count, and
    // advance off the Terms step when the ToS was accepted
    // elsewhere (the mirror checkbox) while the flow sat on
    // it. Emits no events. The app calls this after a grid
    // change or an external acceptance, before showing the
    // panel; the constructor calls it once.
    void refresh();

    // Switch the grid the walkthrough is for. Refuses a blank
    // key, leaving the grid alone. A new grid restarts the
    // flow at the Welcome step (the ToS step reappears when
    // that grid's ToS is not accepted); the completion record
    // is per-app and is untouched. Returns false on refusal.
    bool set_grid_key(const char* grid_key);

    const std::string& grid_key() const { return grid_key_; }
    // Where this grid's Terms of Service can be read, for the
    // Filament / Win32 leg to show above the panel (the M1
    // terms-URL table; "" when the grid has no terms URL).
    const char* terms_url() const;

    // Apply the click at (u, v): u is ignored (the whole row
    // is the button), v picks the row. Refuses a hidden or
    // invalid flow, a non-finite u/v, or a v outside [0, 1];
    // a refused click leaves everything alone. Returns true
    // when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    void set_visible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    TosAcceptance* tos() const { return tos_; }
    ComfortSettings* settings() const { return settings_; }
    const std::string& state_path() const { return state_path_; }
    const std::vector<OnboardingEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(OnboardingEventKind kind);

    // Default persistence path (see the header comment):
    // the same per-user app-data dir as the ToS record.
    static std::string default_onboarding_state_path();

private:
    // The step after `from`, skipping Terms when this grid's
    // ToS is already accepted. kDone has no next step.
    OnboardingStep next_step(OnboardingStep from) const;
    // The step before `from`, skipping Terms when this grid's
    // ToS is already accepted. kWelcome has no previous step.
    OnboardingStep previous_step(OnboardingStep from) const;
    // The row count for a step (Welcome 2, Terms 2, Comfort 5,
    // Done 1).
    static int row_count_for_step(OnboardingStep step);
    // Move to `step`, recompute the panel height, and emit one
    // kStepChanged carrying the step's name and index.
    void go_to_step(OnboardingStep step);
    // Apply one row's action for the current step. Returns
    // false when the action refused (the event list stays
    // empty and last_error carries the reason).
    bool apply_row(int row);
    // Copy the settings' current events into events_ as
    // kSettingChanged.
    void forward_setting_events();
    // Load the completion record from state_path_ ("done=1"
    // only; missing file or malformed lines mean incomplete).
    void load();
    // Write the completion record ("done=1"). A no-op in
    // in-memory mode.
    void save();

    static bool is_blank(const char* key) {
        return key == nullptr || *key == '\0';
    }

    TosAcceptance* tos_ = nullptr;
    ComfortSettings* settings_ = nullptr;
    std::string grid_key_;
    std::string state_path_;
    UiPanel panel_{};
    bool valid_ = false;
    bool visible_ = false;
    bool completed_ = false;
    // Whether this run of the flow has shown the Terms step.
    // Back from Comfort retraces the path actually walked:
    // Terms when the step was shown, Welcome when it was
    // skipped for an already-accepted grid.
    bool visited_terms_ = false;
    OnboardingStep step_ = OnboardingStep::kWelcome;
    std::string last_error_;
    std::vector<OnboardingEvent> events_;
};

}  // namespace lpoculus
