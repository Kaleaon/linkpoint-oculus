// xr_teleport_history.h — M8 teleport history.
//
// The M8.4 logic half: back / forward through the rig positions
// the wearer has actually visited this session, browser-style.
// The wearer teleports around the grid (M7.5 panel, M5.5
// landmarks, the M3 rig's teleport intent) and this remembers
// where they came from, so one Back gets them home without
// opening a panel and hunting for a landmark.
//   * record() is called by the app BEFORE a new teleport, with
//     the position being left (feet + yaw). The record goes on
//     the back stack; the forward stack is cleared — a new
//     teleport after going back abandons the forward path,
//     exactly like a browser. Recording the same position as
//     the top of the back stack is a no-op (a double record of
//     one departure must not stack duplicates), and when the
//     back stack is full the oldest entry drops.
//   * back() moves the rig to the top of the back stack and
//     pushes the rig's current position onto the forward stack;
//     forward() reverses it. Both go through AvatarRig::reset(),
//     so the feet and the yaw are restored exactly as recorded.
//     back() / forward() with an empty stack are refused and
//     leave the rig alone.
//   * back() / forward() are history navigation, NOT new
//     teleports: the app must NOT call record() for them, or
//     the stacks corrupt themselves (a Back would record the
//     position it is leaving, and the next Back would undo it).
//     Only genuine new teleports are recorded.
//   * The move is local only: the rig moves the local view,
//     and sending the movement to the grid waits on the core
//     agent-update path, which does not exist in linkpoint-base
//     yet (follow-up, not a blocker) — exactly the M3 rig's
//     caveat, and the shell invents no movement protocol.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: the rig is the app's, held as a non-owning
// pointer. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real headset. Coordinates follow the xr_math seam:
// SL world, z-up, metres; yaw in degrees, [0, 360), 0 faces +X.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_rig.h"

namespace lpoculus {

// --- History tuning ---------------------------------------------------
// max_entries: the back stack's cap (1..256, default 32 — the same
// display cap as the friends panel / radar, and far more
// teleports than a session's back chain ever needs). The forward
// stack needs no separate cap: it only ever holds positions a
// back() popped, so it is bounded by the back stack's size.
struct TeleportHistoryConfig {
    int max_entries = 32;
};

bool valid_teleport_history_config(const TeleportHistoryConfig& cfg);

// --- One visited position ---------------------------------------------
// A rig position as recorded: feet + yaw, the yaw normalised to
// [0, 360) on record, exactly what AvatarRig::reset() restores.
struct HistoryPosition {
    double feet[3] = {0.0, 0.0, 0.0};
    double yaw_degrees = 0.0;
};

// --- Teleport history ---------------------------------------------------
// Two stacks over the rig positions visited this session. The
// rig is the app's, held as a non-owning pointer; the stacks are
// owned here. A history built on a null rig or an invalid config
// is invalid and refuses every call.
class TeleportHistory {
public:
    explicit TeleportHistory(
        AvatarRig* rig,
        const TeleportHistoryConfig& config = TeleportHistoryConfig());

    // True when the history was built on a live rig and a valid
    // config. False histories refuse every call.
    bool is_valid() const { return valid_; }

    // Record the position being left, before a new teleport.
    // Pushes it on the back stack (dropping the oldest entry
    // when the stack is full), clears the forward stack, and
    // ignores a record identical to the back stack's top. A
    // refused record (null / non-finite feet, non-finite yaw,
    // invalid history) leaves both stacks alone.
    bool record(const double feet[3], double yaw_degrees);

    // Step back: move the rig to the back stack's top, pushing
    // the rig's current position onto the forward stack. Refused
    // with the rig untouched when the back stack is empty. If
    // the rig refuses the move (it cannot — the stored values
    // are finite by construction — but the call is guarded),
    // the stacks are restored and false is returned.
    bool back();

    // Step forward: the mirror of back(), popping the forward
    // stack's top onto the rig and pushing the rig's current
    // position onto the back stack. Refused with the rig
    // untouched when the forward stack is empty.
    bool forward();

    bool can_go_back() const { return !back_.empty(); }
    bool can_go_forward() const { return !forward_.empty(); }
    int back_depth() const { return static_cast<int>(back_.size()); }
    int forward_depth() const {
        return static_cast<int>(forward_.size());
    }

    // Empty both stacks. The rig is left exactly where it is.
    void clear();

    // One line for the mirror window: "history: 2 back, 1
    // forward", or "history: empty" with nothing recorded and
    // nothing to go back or forward to.
    std::string status_line() const;

    AvatarRig* rig() const { return rig_; }
    const TeleportHistoryConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    // The rig move shared by back() and forward(): pop `from`,
    // push the rig's current position onto `to`, reset the rig
    // to the popped position. Returns false (stacks restored,
    // rig untouched) when `from` is empty or the rig refuses.
    bool step(std::vector<HistoryPosition>* from,
              std::vector<HistoryPosition>* to);

    AvatarRig* rig_ = nullptr;
    TeleportHistoryConfig config_;
    bool valid_ = false;
    std::vector<HistoryPosition> back_;
    std::vector<HistoryPosition> forward_;
    std::string last_error_;
};

}  // namespace lpoculus
