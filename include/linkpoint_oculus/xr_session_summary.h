// xr_session_summary.h — M10 session summary.
//
// The M10.6 logic half: the end-of-session stats block the
// mirror window prints at logout, assembled from the
// subsystems that already exist — play time from the M8.6
// SessionClock, messages sent / received from the M4 chat
// log, gestures played from the M9.4 GesturePlayer,
// teleports from the M8.4 TeleportHistory. One block, five
// lines:
//
//   Session summary
//   In-world: 1:23:45 (total 5:01:03)
//   Messages: 3 sent, 12 received
//   Gestures played: 2
//   Teleports: 4
//
// The time is read live from the clock at build time; the
// counts are not, and that is deliberate. The M4 log caps at
// 100 messages and prunes after 300 s, the gesture player
// holds only the gesture playing now, and the teleport
// history holds a capped back-stack — none of them can
// answer "how many this session" by a live read, so the
// summary counts events as they happen and the app forwards
// them: since M17.3 the app's tick watches the chat log and
// notes newly-seen lines itself (note_message() by hand
// remains only when no chat-toast notifier is wired), since
// M17.4 the app's play_gesture() notes the play at call time
// and its tick notes the panel-driven starts (note_gesture()
// by hand remains only when no gesture player is wired), and
// note_teleport() on every genuine new teleport (the same
// place the app calls TeleportHistory::record() — back /
// forward navigation is not a new teleport and is never
// counted). A count read live
// would undercount a long session; a count kept here is exact
// for the session, or it is reset and reads 0. The summary
// owns only its counters; the clock is the app's, held as a
// non-owning pointer, and the summary is invalid on a null
// clock. reset() zeroes the counters (the app calls it after
// showing the block at logout, and again at the next session
// start if it wants a clean slate); it never touches the
// clock — the clock's own reset() is a different decision.
// The app wiring, documented here and not implemented in
// main yet: at logout the app stops the clock, builds the
// block with block(now_s), prints it to the mirror window,
// resets the summary, and then runs the M7.4 teardown in
// order (frame loop stops, resumer stops, bridge logs out,
// bridge unloads). Nothing here calls OpenXR, nothing
// renders, and nothing talks to the grid. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
#pragma once

#include <cstdint>
#include <string>

#include "linkpoint_oculus/xr_gesture.h"
#include "linkpoint_oculus/xr_session_clock.h"

namespace lpoculus {

// --- Session summary --------------------------------------------------
// Counts the session's events as the app forwards them and
// reads the session time live from the M8.6 clock. A refused
// call leaves the counters untouched and sets last_error.
// block() / time_line() are readouts in the clock's style:
// they refuse a non-finite or negative now_s ("" + last_error),
// and a now_s earlier than the session start reads the
// elapsed as 0 and the total as the accumulated total alone
// (the clock's own readout behaviour) rather than inventing
// a time.
class SessionSummary {
public:
    explicit SessionSummary(SessionClock* clock) : clock_(clock) {
        valid_ = (clock_ != nullptr);
    }

    // True when the summary was built on a live clock. False
    // summaries refuse every call.
    bool is_valid() const { return valid_; }

    // Count one chat message: sent when from_self is true
    // (the wearer's own line), received otherwise. Refuses
    // on an invalid summary.
    bool note_message(bool from_self);
    // Count one gesture played. Refuses an invalid kind or
    // an invalid summary.
    bool note_gesture(GestureKind kind);
    // Count one genuine new teleport. Refuses on an invalid
    // summary. Back / forward history navigation is not a
    // new teleport — the app never calls this for it.
    bool note_teleport();

    // Zero all four counters. Refuses on an invalid summary
    // (the counters are 0 already, so nothing changes). The
    // clock is untouched.
    bool reset();

    uint64_t messages_sent() const { return messages_sent_; }
    uint64_t messages_received() const { return messages_received_; }
    uint64_t gestures_played() const { return gestures_played_; }
    uint64_t teleports() const { return teleports_; }

    // The time line: "In-world: 1:23:45 (total 5:01:03)" —
    // the session's elapsed plus the accumulated total, both
    // read live from the clock at now_s. "" + last_error on
    // an invalid summary or a non-finite / negative now_s.
    std::string time_line(double now_s) const;
    // The messages line: "Messages: 3 sent, 12 received".
    // "" + last_error on an invalid summary.
    std::string messages_line() const;
    // The gestures line: "Gestures played: 2". "" +
    // last_error on an invalid summary.
    std::string gestures_line() const;
    // The teleports line: "Teleports: 4". "" + last_error
    // on an invalid summary.
    std::string teleports_line() const;

    // The whole block: "Session summary" plus the four lines
    // in order, joined with '\n', no trailing newline.
    // "session summary: invalid" for an invalid summary;
    // "" + last_error on a non-finite / negative now_s.
    std::string block(double now_s) const;

    SessionClock* clock() const { return clock_; }
    const std::string& last_error() const { return last_error_; }

private:
    SessionClock* clock_ = nullptr;
    bool valid_ = false;
    uint64_t messages_sent_ = 0;
    uint64_t messages_received_ = 0;
    uint64_t gestures_played_ = 0;
    uint64_t teleports_ = 0;
    mutable std::string last_error_;
};

}  // namespace lpoculus
