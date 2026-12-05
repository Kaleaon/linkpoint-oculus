// xr_logout.h — M7 in-VR logout / quit flow.
//
// The M7.4 logic half: the wearer ends the session without
// taking the headset off. LogoutFlow owns that rule — a
// confirm panel on the M7.1 panel pattern (one UiPanel, two
// rows, handle_ui_event() taking a UiPointer click straight
// off the aim ray), and, once the wearer confirms, the
// session teardown in the order the app must run it:
//   1. the frame loop stops (the app's hook — nothing
//      renders or locates after this point),
//   2. the SessionResumer stops (an in-flight reconnect
//      attempt is cancelled and joined, the stored
//      password is zeroed — a reconnect must never race
//      the logout),
//   3. the base bridge logs out (lp_logout through the
//      loaded DLL; a safe no-op when nothing is linked),
//   4. the base bridge unloads (the app's hook — the
//      DLL is dropped only after the session is gone).
//   5. the diagnostics flush is requested (the app's
//      hook — the M1 queued reports go out on the
//      background thread the hook runs, mirror_window's
//      flush_reports_async; the flush needs neither the
//      DLL nor the frame loop, so it runs last, after
//      everything else is torn down). M12.6.
// The order matters: logging out while a reconnect login
// is in flight on the worker thread would race lp_login
// against lp_logout, and unloading the DLL under a live
// session would strand the grid circuit. The flow records
// every step it ran, in order, in teardown_steps() —
// the harness proves the order, the app trusts it. Both
// teardown paths (this flow and VrApp::stop_session)
// may request the flush for one logout: a flush on an
// empty queue sends nothing, and two overlapping flushes
// can at most re-POST one report (the ingest dedupes by
// id), so the double request is benign.
//
// Two endings share the one panel: request_logout() ends
// the session and returns the wearer to the login screen;
// request_quit() ends the session and then asks the app to
// exit (quit_requested() is true after a confirmed quit).
// Both go through the same confirm panel and the same
// teardown; only the outcome differs. Cancel returns to
// the world with nothing torn down.
//
// The frame-loop stop and bridge-unload steps are injected
// as hooks (std::function, may be empty — an empty hook
// skips its step and the step is simply not recorded), so
// the logic half is provable on the Linux dev VM without
// a frame loop or a DLL to unload. The bridge and the
// resumer are the app's, held as non-owning pointers, and
// may be null: a null resumer / bridge skips its step.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid except through BaseBridge::logout().
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-
// HEADSET until a Windows + Rift run proves it against a
// real headset, and UNVERIFIED-AGAINST-REAL-DLL until
// proven against a real linkpoint_base.dll — the mock
// base's lp_logout is a no-op, so the harness proves the
// call is made in the right order, not what the real DLL
// does with it. The Filament leg that draws the panel and
// where it floats in the world are Windows-gated; where
// the panel lives is Joe's call when work reaches it.
// Coordinates follow the xr_math seam: SL world, z-up,
// metres. The panel faces its local +X, u along +Y, v
// along +Z, like every UiPanel.
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "linkpoint_oculus/base_bridge.h"
#include "linkpoint_oculus/xr_session_resume.h"
#include "linkpoint_oculus/xr_ui.h"

namespace lpoculus {

// --- Logout endings ---------------------------------------------------
// kLogout: end the session, return to the login screen.
// kQuit: end the session, then exit the app.
enum class LogoutMode : int {
    kLogout = 0,
    kQuit = 1,
};

// --- Flow states ------------------------------------------------------
// kHidden: the panel is not shown and no flow is open.
// kConfirming: the panel is shown, awaiting confirm /
// cancel. kDone: a confirm ran the teardown to completion.
enum class LogoutState : int {
    kHidden = 0,
    kConfirming = 1,
    kDone = 2,
};

// --- Flow outcomes ----------------------------------------------------
// kNone: no confirm has run (or the last flow was
// cancelled). kLoggedOut: a logout confirm ran the
// teardown. kQuit: a quit confirm ran the teardown and
// the app should exit.
enum class LogoutOutcome : int {
    kNone = 0,
    kLoggedOut = 1,
    kQuit = 2,
};

// --- Panel rows -------------------------------------------------------
// Two rows, top to bottom: confirm, cancel. The confirm
// row's label depends on the mode.
enum class LogoutPanelRow : int {
    kConfirm = 0,
    kCancel = 1,
};

// Two rows on the panel.
inline constexpr int kLogoutPanelRowCount = 2;

// --- Flow events ------------------------------------------------------
// One event per transition, in order. kTeardownStep
// carries the step name (see teardown_steps()); the
// other kinds carry an empty step.
enum class LogoutEventKind : int {
    kOpened = 0,
    kCancelled = 1,
    kConfirmed = 2,
    kTeardownStep = 3,
};

struct LogoutEvent {
    LogoutEventKind kind = LogoutEventKind::kOpened;
    std::string step;
};

// --- Teardown hooks ---------------------------------------------------
// stop_frame_loop: the app stops its frame loop (nothing
// renders or locates after this). unload_bridge: the app
// drops the base DLL (only after the session is gone).
// request_diagnostics_flush: the app asks for the M1
// queued reports to be sent — on the background thread
// (mirror_window's flush_reports_async), never on the
// teardown path itself. Either hook may be empty — an
// empty hook skips its step and the step is simply not
// recorded.
struct LogoutTeardownHooks {
    std::function<void()> stop_frame_loop;
    std::function<void()> unload_bridge;
    std::function<void()> request_diagnostics_flush;
};

// --- Teardown step names ----------------------------------------------
// The names recorded in teardown_steps(), in run order.
inline constexpr const char* kLogoutStepFrameLoop = "frame_loop_stopped";
inline constexpr const char* kLogoutStepResumer = "resumer_stopped";
inline constexpr const char* kLogoutStepBridgeLogout = "bridge_logged_out";
inline constexpr const char* kLogoutStepBridgeUnload = "bridge_unloaded";
inline constexpr const char* kLogoutStepDiagnosticsFlush =
    "diagnostics_flushed";

// --- Default panel geometry -------------------------------------------
// A panel 0.9 m wide by 0.4 m high (2 rows of 0.2 m),
// centred 1.5 m in front of the origin at 1.6 m up,
// facing +X — the same reach and height as the settings
// panel, half the height. The caller may pass any valid
// UiPanel instead.
UiPanel default_logout_panel(int panel_id = 0);

// --- In-VR logout / quit flow -----------------------------------------
// Owns the panel geometry and the visibility flag; the
// bridge and the resumer are the app's, held as
// non-owning pointers (either may be null). events()
// returns this flow's events since the last request_*()
// call; teardown_steps() returns the ordered step names
// of the last confirm (empty until one runs). The flow
// is valid only when built on a valid UiPanel; an
// invalid panel refuses every request and click.
class LogoutFlow {
public:
    LogoutFlow(BaseBridge* bridge, SessionResumer* resumer,
               const UiPanel& panel,
               const LogoutTeardownHooks& hooks = LogoutTeardownHooks());
    LogoutFlow(BaseBridge* bridge, SessionResumer* resumer,
               const LogoutTeardownHooks& hooks = LogoutTeardownHooks())
        : LogoutFlow(bridge, resumer, default_logout_panel(), hooks) {}

    // True when the panel was built on a valid UiPanel.
    // False flows refuse every request and click.
    bool is_valid() const { return valid_; }

    // The row a v coordinate lands in, 0..1 top to bottom,
    // or -1 for a non-finite v or one outside [0, 1]. A
    // click exactly on the row boundary (v = 0.5) belongs
    // to the row below it (the cancel row).
    static int row_at(double v);

    // The label for a row, "" for an out-of-range row or
    // while the panel is not confirming. Row 0 reads
    // "Log out — confirm" / "Quit app — confirm" for the
    // current mode; row 1 reads "Cancel".
    std::string row_label(int row) const;

    // Open the confirm panel for a logout (return to the
    // login screen) or a quit (logout, then exit the
    // app). Allowed from kHidden and from kDone (a new
    // flow after the last one finished); refused while a
    // flow is already confirming, or when the flow is
    // invalid. A refused request leaves the state alone.
    // Returns true when the panel opened.
    bool request_logout();
    bool request_quit();

    // Run the teardown (frame loop stops, resumer stops,
    // bridge logs out, bridge unloads) and enter kDone
    // with the outcome for the current mode. Allowed
    // only while confirming; a refused confirm leaves
    // the state alone. Returns true when the teardown ran.
    bool confirm();

    // Close the panel without tearing anything down and
    // return to kHidden with outcome kNone. Allowed only
    // while confirming; a refused cancel leaves the state
    // alone. Returns true when the panel closed.
    bool cancel();

    // Apply the click at (u, v): u is ignored (the whole
    // row is the button), v picks the row — row 0
    // confirms, row 1 cancels. Refuses a hidden or
    // invalid panel, a non-finite u/v, or a v outside
    // [0, 1]; a refused click tears nothing down.
    // Returns true when a row's action ran.
    bool handle_click(double u, double v);
    // Wiring shortcut for the frame loop: takes a UiPointer
    // event, ignores anything that is not a click on this
    // panel's id, and applies the click's u/v. Returns true
    // when a click ran.
    bool handle_ui_event(const UiEvent& event);

    LogoutState state() const { return state_; }
    LogoutMode mode() const { return mode_; }
    LogoutOutcome outcome() const { return outcome_; }
    // True after a confirmed quit: the app should exit
    // once the teardown has run.
    bool quit_requested() const {
        return outcome_ == LogoutOutcome::kQuit;
    }
    bool visible() const { return visible_; }

    const UiPanel& panel() const { return panel_; }
    BaseBridge* bridge() const { return bridge_; }
    SessionResumer* resumer() const { return resumer_; }
    const std::vector<LogoutEvent>& events() const { return events_; }
    const std::vector<std::string>& teardown_steps() const {
        return teardown_steps_;
    }
    const std::string& last_error() const { return last_error_; }

    static const char* state_name(LogoutState state);
    static const char* mode_name(LogoutMode mode);
    static const char* outcome_name(LogoutOutcome outcome);
    static const char* event_name(LogoutEventKind kind);
    static const char* row_name(LogoutPanelRow row);

private:
    // Record one teardown step (event + step name).
    void record_step(const char* step);

    BaseBridge* bridge_ = nullptr;
    SessionResumer* resumer_ = nullptr;
    UiPanel panel_{};
    LogoutTeardownHooks hooks_;
    bool valid_ = false;
    bool visible_ = false;
    LogoutState state_ = LogoutState::kHidden;
    LogoutMode mode_ = LogoutMode::kLogout;
    LogoutOutcome outcome_ = LogoutOutcome::kNone;
    std::string last_error_;
    std::vector<LogoutEvent> events_;
    std::vector<std::string> teardown_steps_;
};

}  // namespace lpoculus
