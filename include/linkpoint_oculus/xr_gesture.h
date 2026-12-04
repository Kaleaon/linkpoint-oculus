// xr_gesture.h — M9 gestures / emotes.
//
// The M9.4 logic half: the local gesture state machine — the
// gesture the wearer's avatar is currently doing (wave, nod,
// point, and the rest), as start / stop / tick over one
// gesture at a time. SL viewers play emotes as avatar
// animations; this module is the shell-side state the core
// animation path will drive once it exists:
//   * one gesture at a time — starting a gesture while one
//     is playing stops the old one first (kStopped for the
//     old gesture, then kStarted for the new one, in that
//     order), so the avatar never plays two emotes at once.
//   * one-shot vs looping — each gesture in the table is one
//     or the other. A one-shot gesture (nod, shrug, bow,
//     laugh) finishes on its own after its default duration
//     (kFinished, at the exact end time); a looping gesture
//     (wave, point, clap, dance) plays until stop() is
//     called and never finishes on a tick.
//   * the clock is absolute seconds, like the chat log and
//     the toast queue: start() / stop() / tick() take a
//     now_s, a backwards clock is refused and leaves the
//     state untouched, and a non-finite now is refused.
//     The one-shot expiry boundary is inclusive: a tick at
//     exactly start + duration finishes the gesture.
//   * queries — current_kind() (kInvalid when idle),
//     elapsed(now_s) (seconds since the start, -1 when
//     idle), progress(now_s) (0..1 for a one-shot gesture,
//     -1 when idle or looping — a looping gesture has no
//     defined end), summary_line(now_s) for the mirror
//     window.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: there is no lp_* animation surface in
// linkpoint-base yet — start() / stop() only *record* the
// request as events; sending a gesture to the grid (and
// the avatar actually animating) waits on the core
// animation path (follow-up, not a blocker), and the shell
// invents no gesture protocol. The Filament leg that draws
// the avatar doing the gesture is Windows-gated. All of it
// is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset.
// Times are seconds, >= 0; durations are the table's
// defaults for one-shot gestures (looping gestures carry
// -1, "no defined end").
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- Gestures -----------------------------------------------------------
// The gestures the shell knows, in display order. kInvalid is
// not a gesture — it is the "no gesture" value (idle, or a
// refused lookup).
enum class GestureKind : int32_t {
    kWave = 0,
    kNod = 1,
    kPoint = 2,
    kShrug = 3,
    kBow = 4,
    kClap = 5,
    kLaugh = 6,
    kDance = 7,
    kInvalid = -1,
};

// One row of the gesture table: the kind, its lowercase name
// ("wave"), whether it loops until stopped, and its default
// duration in seconds for one-shot gestures (-1 for looping
// gestures, which have no defined end).
struct GestureInfo {
    GestureKind kind = GestureKind::kInvalid;
    const char* name = "";
    bool looping = false;
    double default_duration_s = -1.0;
};

// The eight gestures, in display order: wave, nod, point,
// shrug, bow, clap, laugh, dance.
std::vector<GestureKind> all_gestures();

// "wave", "nod", "point", "shrug", "bow", "clap", "laugh",
// "dance"; "" for kInvalid or anything else.
const char* gesture_name(GestureKind kind);

// The info row for a gesture, or false for kInvalid /
// anything else (leaves `out` alone).
bool gesture_info(GestureKind kind, GestureInfo* out);

// Look a gesture up by its lowercase name ("wave"); false
// for anything else (leaves `out` alone). The match is
// exact — names are internal identifiers, not user text.
bool gesture_from_name(const std::string& name, GestureKind* out);

// --- Gesture events -----------------------------------------------------
// One call's events, in order. kStarted / kStopped /
// kFinished carry the gesture; `at_s` is the now_s the call
// was made with, except kFinished, whose at_s is the exact
// end time (start + duration) — the tick may have landed
// after it. A start() that replaces a playing gesture emits
// kStopped for the old gesture first, then kStarted for the
// new one.
enum class GestureEventKind : int32_t {
    kStarted = 0,
    kStopped = 1,
    kFinished = 2,
};

struct GestureEvent {
    GestureEventKind kind = GestureEventKind::kStarted;
    GestureKind gesture = GestureKind::kInvalid;
    double at_s = 0.0;
};

// --- Gesture player -----------------------------------------------------
// Owns the current gesture (at most one). Every mutating call
// clears events() first and then pushes that call's events,
// so events() always reads as "what this call did". A refused
// call leaves the gesture state untouched and sets
// last_error. tick() is the exception: it reports one
// kFinished when a one-shot gesture ends on that tick, and
// nothing otherwise.
class GesturePlayer {
public:
    GesturePlayer() = default;

    // Start a gesture at now_s. Refuses an invalid kind, a
    // non-finite now, or a backwards clock. Starting while a
    // gesture is playing stops the old one first (kStopped
    // for the old gesture, then kStarted for the new one).
    // Emits kStarted (plus kStopped for the replaced
    // gesture, when there was one).
    bool start(GestureKind kind, double now_s);
    // Stop the playing gesture at now_s. Refuses when idle,
    // a non-finite now, or a backwards clock. Emits
    // kStopped.
    bool stop(double now_s);

    // Advance the clock to now_s. Refuses a non-finite now
    // or a backwards clock (nothing advances). A one-shot
    // gesture whose end time (start + duration) has been
    // reached ends: the player goes idle and kFinished is
    // emitted at the exact end time. A looping gesture
    // never finishes on a tick, and an idle player ticks
    // silently (the clock still advances, so a later start
    // is checked against it).
    bool tick(double now_s);

    // True while a gesture is playing.
    bool is_playing() const { return playing_; }
    // The gesture playing now, or kInvalid when idle.
    GestureKind current_kind() const {
        return playing_ ? current_ : GestureKind::kInvalid;
    }
    // Seconds since the current gesture started at now_s,
    // or -1 when idle. A now_s before the start reads 0
    // (a query, not a clock check — it never sets an
    // error).
    double elapsed(double now_s) const;
    // Progress through a one-shot gesture at now_s, 0..1
    // (1 exactly at the end time and past it), or -1 when
    // idle or when the playing gesture loops (no defined
    // end). A now_s before the start reads 0. A query, not
    // a clock check — it never sets an error.
    double progress(double now_s) const;

    // One line for the mirror window: "Gesture: wave
    // (looping, 3.2 s)" for a looping gesture, "Gesture:
    // nod (1.2 / 1.5 s)" for a one-shot gesture (elapsed /
    // duration), "Gesture: none" when idle.
    std::string summary_line(double now_s) const;

    const std::vector<GestureEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(GestureEventKind kind);

private:
    bool playing_ = false;
    GestureKind current_ = GestureKind::kInvalid;
    double start_s_ = 0.0;
    double last_now_s_ = 0.0;
    bool has_clock_ = false;
    mutable std::string last_error_;
    std::vector<GestureEvent> events_;
};

}  // namespace lpoculus
