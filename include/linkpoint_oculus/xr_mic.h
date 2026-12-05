// xr_mic.h — M10 push-to-talk / mic mute.
//
// The M10.2 logic half: the local half of voice chat — the
// wearer's mic mute toggle and the push-to-talk hold state,
// as the shell state the M5.6 transport will read once it
// exists. There is no audio capture here and no voice
// transport: this module only answers "is the mic live
// right now", so the transport (when the core grows one)
// never has to reason about mute, mode, or the talk
// button.
//   * modes — kOpen: the mic is live whenever it is not
//     muted. kPushToTalk: the mic is live only while the
//     talk button is held. The default is kOpen.
//   * mute wins over hold — muting while the talk button
//     is held silences the mic, and the hold itself is
//     remembered: unmuting while still holding starts
//     transmitting again immediately, with no fresh press.
//     Muting never clears the hold; only a release does.
//   * mode changes clear the hold — a held button in
//     push-to-talk mode must not leak into open mode, and
//     switching back to push-to-talk must not transmit on
//     a stale hold the wearer is no longer pressing.
//   * events — every mutating call clears events() first
//     and then pushes that call's events, so events()
//     always reads as "what this call did" (the
//     GesturePlayer pattern). The action event comes
//     first, then the live-change it causes: muting a
//     live mic emits kMuted then kTalkStopped; unmuting
//     into a live mic emits kUnmuted then kTalkStarted;
//     a mode change that flips the live state emits
//     kModeChanged then kTalkStarted / kTalkStopped. A
//     call that changes nothing (muting an already-muted
//     mic, pressing talk in open mode, releasing a talk
//     button that is not held, setting the current mode)
//     is a no-op success with no events.
//   * session drops — the MicState is owned by the app for
//     the whole process, not by the session: a drop and a
//     reconnect (M7.2) never touch it, so the mute and the
//     mode the wearer chose survive the drop. There is no
//     reset() and nothing in the resumer calls one — mute
//     and mode are the wearer's choices, not session state.
//     The state is persisted to disk by the MicStateStore
//     (M16.1, on the M6.2 store pattern) — an app restart
//     comes back on the wearer's last mute + mode, applied
//     by the app at startup; the talk hold is never
//     persisted, it is a live button.
//   * no clock — the hold is edge-driven: the app reads the
//     Touch button state each frame and feeds it with
//     set_talk_held(), and repeated calls with the same
//     value are no-ops. Nothing here is timed, so there is
//     no now_s and no backwards-clock refusal.
// Nothing here calls OpenXR, nothing captures audio,
// nothing renders, and nothing talks to the grid: there
// is no lp_* voice surface in linkpoint-base yet — the
// transport that will read is_live() waits on it
// (follow-up, not a blocker), and the shell invents no
// voice protocol. The Win32 / Filament leg that binds the
// talk button and draws the mic indicator is
// Windows-gated. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against a real headset and a real voice feed.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Mic modes ----------------------------------------------------------
// kOpen: live whenever unmuted. kPushToTalk: live only
// while the talk button is held.
enum class MicMode : int32_t {
    kOpen = 0,
    kPushToTalk = 1,
};

// "open mic" / "push-to-talk"; "" for anything else.
const char* mic_mode_name(MicMode mode);

// --- Mic events ---------------------------------------------------------
// One call's events, in order. kMuted / kUnmuted /
// kModeChanged are the action; kTalkStarted /
// kTalkStopped are the live-state change the action
// caused, when it caused one.
enum class MicEventKind : int32_t {
    kMuted = 0,
    kUnmuted = 1,
    kTalkStarted = 2,
    kTalkStopped = 3,
    kModeChanged = 4,
};

struct MicEvent {
    MicEventKind kind = MicEventKind::kMuted;
};

// --- Mic state ----------------------------------------------------------
// Owns the wearer's mic state: the mode, the mute, and the
// talk-button hold. A refused call leaves the state
// untouched and sets last_error. Queries never set an
// error.
class MicState {
public:
    MicState() = default;

    MicMode mode() const { return mode_; }
    bool is_muted() const { return muted_; }
    bool is_talk_held() const { return talk_held_; }

    // The effective mic state the M5.6 transport will read:
    // live when unmuted and (open mode, or the talk button
    // is held in push-to-talk mode).
    bool is_live() const;

    // Switch modes. Refuses anything that is not kOpen or
    // kPushToTalk. Setting the current mode is a no-op
    // success with no events. A real switch clears the talk
    // hold and emits kModeChanged, plus kTalkStarted /
    // kTalkStopped when the live state flips.
    bool set_mode(MicMode mode);

    // Mute / unmute. Setting the current mute state is a
    // no-op success with no events. A real change emits
    // kMuted / kUnmuted, plus kTalkStopped when muting a
    // live mic, plus kTalkStarted when unmuting into a
    // live mic (open mode, or push-to-talk with the button
    // still held). The hold survives a mute toggle.
    bool set_muted(bool muted);
    bool toggle_muted() { return set_muted(!muted_); }

    // The talk button. press_talk() in open mode is a
    // no-op success (the mic is already live; holding
    // means nothing there and is not recorded). In
    // push-to-talk mode a press records the hold and
    // emits kTalkStarted when the mic goes live (not
    // muted); pressing while already held is a no-op
    // success. release_talk() when not held is a no-op
    // success; releasing a held button clears the hold
    // and emits kTalkStopped when the mic was live.
    bool press_talk();
    bool release_talk();
    // Feed the raw button state each frame: the same as
    // press_talk() / release_talk() for the value it is
    // given, so repeated calls with the same value are
    // no-ops.
    bool set_talk_held(bool held);

    // One line for the mirror window: "Mic: live (open
    // mic)" / "Mic: muted" / "Mic: live (push-to-talk)"
    // / "Mic: push-to-talk (not talking)". Muted wins
    // over the mode in the line, the way it wins over the
    // hold in is_live().
    std::string summary_line() const;

    const std::vector<MicEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(MicEventKind kind);

private:
    MicMode mode_ = MicMode::kOpen;
    bool muted_ = false;
    bool talk_held_ = false;
    mutable std::string last_error_;
    std::vector<MicEvent> events_;
};

}  // namespace lpoculus
