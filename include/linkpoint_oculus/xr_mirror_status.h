// xr_mirror_status.h — M7 mirror-window status consolidation.
//
// The M7.3 logic half: the one status block the mirror window
// shows, so the desktop view is one glance instead of five
// separate lines. MirrorStatus is a view, not a state machine —
// it owns nothing and stores no session state of its own. The
// caller hands it non-owning pointers to the subsystems that
// already exist (any of them may be null: a subsystem that is
// not wired yet reads as "no data" instead of crashing the
// block, so the block keeps its five-line shape while the shell
// grows), and block() assembles the lines:
//
//   login: <session line>          — the SessionResumer's line
//     when one is wired (connected / reconnecting / failed ...),
//     else the LoginController's state name, else "no session"
//   <frame timing hud line>        — "no frames yet" / "frame
//     11.1 ms mean, 11.1 ms p95, 90.0 fps, 0 dropped"
//   <boundary status line>         — "no bounds yet" / "boundary
//     clear, 1.50 m to edge"
//   idle: <idle status line>       — "active, idle 12 s" /
//     "away, idle 642 s"
//   comfort: <comfort summary>     — "snap 45°, smooth,
//     standing, eye 1.70 m, walk 3.0 m/s, vignette off"
//
// warning_active() is the mirror window's highlight signal:
// true while the boundary guard is warning, the wearer is
// away, the login failed / is not linked / was refused for
// ToS, or the resumer has failed its retries. The block itself
// never hides a warning behind a summary — every line is
// always present.
// block() refuses a non-finite or negative now_s (returns ""
// and sets last_error); the per-line accessors take the same
// clock the idle tracker and the resumer use, so a backwards
// clock against the resumer falls back to the controller's
// state name rather than inventing a line. Nothing here calls
// OpenXR, nothing renders, and nothing talks to the grid:
// the Win32 leg that paints the block in the mirror window
// is Windows-gated. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real headset.
#pragma once

#include <string>

#include "linkpoint_oculus/login_controller.h"
#include "linkpoint_oculus/xr_boundary.h"
#include "linkpoint_oculus/xr_comfort.h"
#include "linkpoint_oculus/xr_frame_timing.h"
#include "linkpoint_oculus/xr_idle.h"
#include "linkpoint_oculus/xr_session_resume.h"

namespace lpoculus {

// --- Mirror status block ----------------------------------------------
// Assembles the mirror window's five-line status block from the
// subsystems it is handed. Every pointer is non-owning and may be
// null; a null subsystem reads as "no data" (login reads "no
// session" when both the resumer and the controller are null).
// The caller keeps the subsystems alive for the MirrorStatus's
// lifetime. Threading: the subsystems are read, never written —
// the LoginController and SessionResumer are thread-safe for
// these reads; the rest are read on the frame loop's thread, as
// they are everywhere else.
class MirrorStatus {
public:
    MirrorStatus(LoginController* controller, FrameTiming* timing,
                 BoundaryGuard* boundary, IdleTracker* idle,
                 ComfortSettings* comfort,
                 SessionResumer* resumer = nullptr)
        : controller_(controller),
          timing_(timing),
          boundary_(boundary),
          idle_(idle),
          comfort_(comfort),
          resumer_(resumer) {}

    // The login line: "login: <line>". Prefers the resumer's
    // status_line(now_s) when a resumer is wired; when it comes
    // back empty (a bad / backwards clock) falls back to the
    // controller's state name; with no resumer and no
    // controller, "login: no session". Never returns "".
    std::string login_line(double now_s);

    // The frame-timing line: the timing's hud_line() verbatim
    // ("no frames yet" before any frame, "frame 11.1 ms mean,
    // ..." after), or "frame: no data" with no timing wired.
    std::string frame_line() const;

    // The boundary line: the guard's status_line() verbatim
    // ("no bounds yet" / "boundary clear, 1.50 m to edge"),
    // or "boundary: no data" with no guard wired.
    std::string boundary_line() const;

    // The idle line: "idle: <idle status>" ("idle: active,
    // idle 12 s" / "idle: away, idle 642 s"), or "idle: no
    // data" with no tracker wired.
    std::string idle_line(double now_s) const;

    // The comfort summary: "comfort: snap 45°, smooth,
    // standing, eye 1.70 m, walk 3.0 m/s, vignette off" —
    // turn (snap angle while snap turning, "smooth turn"
    // while smooth), locomotion, posture, the effective eye
    // height, the walk speed, and the vignette ("off" or its
    // strength). "comfort: no data" with no settings wired.
    std::string comfort_line() const;

    // The whole block: the five lines in order, joined with
    // '\n', no trailing newline. Refuses a non-finite or
    // negative now_s (returns "" and sets last_error).
    std::string block(double now_s);

    // True while anything in the block wants the mirror
    // window's attention: the boundary guard warning, the
    // wearer away, the login failed / not linked / refused
    // for ToS, or the resumer failed after its retries.
    bool warning_active() const;

    LoginController* controller() const { return controller_; }
    FrameTiming* timing() const { return timing_; }
    BoundaryGuard* boundary() const { return boundary_; }
    IdleTracker* idle() const { return idle_; }
    ComfortSettings* comfort() const { return comfort_; }
    SessionResumer* resumer() const { return resumer_; }
    const std::string& last_error() const { return last_error_; }

private:
    LoginController* controller_ = nullptr;
    FrameTiming* timing_ = nullptr;
    BoundaryGuard* boundary_ = nullptr;
    IdleTracker* idle_ = nullptr;
    ComfortSettings* comfort_ = nullptr;
    SessionResumer* resumer_ = nullptr;
    mutable std::string last_error_;
};

}  // namespace lpoculus
