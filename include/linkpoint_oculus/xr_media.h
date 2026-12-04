// xr_media.h — M5 media on a prim / MOAP.
//
// The M5.7 logic half: the shell-side media URL + playback state
// for each prim that carries shared media (SL MOAP — media on a
// prim). The core hands the shell the prims' media URLs and
// playback state; this module turns them into the per-prim media
// state the VR panel drives:
//   * one entry per prim — a prim carries at most one media URL
//     at a time (SL behaviour: one media texture per face set,
//     one URL per prim for the shell's purposes). Setting media
//     on a prim that already has it replaces the URL and resets
//     playback to stopped at 0 s; the volume is kept across a
//     URL change (a new video should not blast the user's ears).
//   * playback — stopped / playing / paused per prim. play()
//     only from stopped or paused, pause() only from playing,
//     stop() only from playing or paused; refusals leave the
//     entry untouched. tick(dt) advances the playing entries'
//     clocks; a known duration ends playback at the end
//     (kEnded, current pinned at the duration) unless loop is
//     on, in which case the clock wraps and playback continues.
//   * volume — per-prim, 0.0 to 1.0; out-of-range refused.
//   * seek — clamps to [0, duration] when the duration is
//     known; seeking a playing entry keeps it playing.
//   * autoplay / loop / duration — silent config the core
//     reports (autoplay starts playback when the core says so;
//     the shell never auto-plays on its own). Duration -1
//     means unknown (a live stream, or the core hasn't told us
//     yet); tick() never ends an unknown-duration entry.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: no lp_* media surface exists in
// linkpoint-base yet — the per-prim media state is the
// shell-side state the core calls will feed when that
// surface lands (follow-up, not a blocker), and the shell
// invents no media protocol. set / play / pause / stop /
// seek / volume only *record* the request as events; the
// grid-side effect is the core's job once the surface
// exists. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves
// it against live grid data.
// Ids are grid UUID strings as handed over by the core; this
// module only requires them non-empty (<= 128 chars), unique
// within the media map, and never invents or validates their
// format. URLs must be http:// or https:// (MOAP serves web
// media), non-empty, <= 2048 chars, with something after the
// scheme. Durations are seconds, > 0 when known; times are
// seconds, >= 0; tick steps are seconds, >= 0.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lpoculus {

// --- Playback state -----------------------------------------------------
enum class MediaState : int32_t {
    kStopped = 0,
    kPlaying = 1,
    kPaused = 2,
};

// "stopped", "playing", "paused"; "unknown" for anything else.
const char* media_state_name(MediaState state);

// --- One prim's media ---------------------------------------------------
// prim_id is the grid prim id (UUID string, non-empty, <= 128
// chars). url is the media URL (http:// or https://, non-empty,
// <= 2048 chars). state is the playback state. volume is 0.0
// to 1.0. autoplay / loop are the core-reported flags.
// duration_s is the media length in seconds, or -1 when
// unknown. current_s is the playback clock in seconds.
struct MediaEntry {
    std::string prim_id;
    std::string url;
    MediaState state = MediaState::kStopped;
    double volume = 1.0;
    bool autoplay = false;
    bool loop = false;
    double duration_s = -1.0;
    double current_s = 0.0;
};

// prim_id non-empty (<= 128 chars), url http(s)://, non-empty
// (<= 2048 chars) with something after the scheme, volume in
// [0, 1], duration -1 (unknown) or > 0, current >= 0 and (when
// the duration is known) <= duration.
bool valid_media_entry(const MediaEntry& entry);

// --- Media config -------------------------------------------------------
struct MediaConfig {
    std::size_t max_surfaces = 64;  // tracked-prim cap
};

// max_surfaces in [1, 256].
bool valid_media_config(const MediaConfig& cfg);

// --- Media events -------------------------------------------------------
// One call's events, in order. kMediaSet / kPlaying / kPaused /
// kStopped / kEnded / kCleared / kVolumeChanged / kSeeked carry
// the prim id; kEnded also carries the final clock in
// current_s. Autoplay / loop / duration changes are silent
// config — no event.
enum class MediaEventKind : int32_t {
    kMediaSet = 0,
    kPlaying = 1,
    kPaused = 2,
    kStopped = 3,
    kEnded = 4,
    kCleared = 5,
    kVolumeChanged = 6,
    kSeeked = 7,
};

struct MediaEvent {
    MediaEventKind kind = MediaEventKind::kMediaSet;
    std::string prim_id;
    double current_s = 0.0;
};

// --- Media on a prim ----------------------------------------------------
// Owns the per-prim media map. Every mutating call clears
// events() first and then pushes that call's events, so
// events() always reads as "what this call did". A refused
// call leaves the media map untouched and sets last_error.
// tick() is the exception: it reports one kEnded per entry
// that ends on that tick, in prim-id order.
class MediaSurface {
public:
    explicit MediaSurface(const MediaConfig& config = MediaConfig())
        : config_(config) {}

    // Set (or replace) a prim's media URL. A fresh entry is
    // stopped at 0 s, volume 1.0, autoplay / loop off, duration
    // unknown. Replacing an entry resets its state to stopped
    // at 0 s, clears autoplay / loop / duration, and KEEPS the
    // volume. Refuses an invalid prim id or URL, or a new prim
    // when already at max_surfaces. Emits kMediaSet.
    bool set_media(const std::string& prim_id, const std::string& url);

    // Drop a prim's media entry entirely. Refuses an unknown
    // prim id. Emits kCleared.
    bool clear_media(const std::string& prim_id);

    // Start playback. Refuses an unknown prim id or an entry
    // already playing. Emits kPlaying.
    bool play(const std::string& prim_id);
    // Pause playback. Refuses an unknown prim id or an entry
    // not playing. Emits kPaused.
    bool pause(const std::string& prim_id);
    // Stop playback (clock back to 0). Refuses an unknown prim
    // id or an entry already stopped. Emits kStopped.
    bool stop(const std::string& prim_id);

    // Set a prim's volume (0.0 to 1.0). Refuses an unknown
    // prim id or an out-of-range / non-finite volume. Emits
    // kVolumeChanged.
    bool set_volume(const std::string& prim_id, double volume);
    // Seek a prim's clock. Refuses an unknown prim id or a
    // negative / non-finite time; a time past a known duration
    // is pinned to the duration, not refused. Seeking a playing
    // entry keeps it playing. Emits kSeeked.
    bool seek(const std::string& prim_id, double time_s);
    // The core reports a prim's media length: -1 unknown, or
    // > 0 seconds. Refuses an unknown prim id or any other
    // value. Silent (no event). A duration shorter than the
    // current clock pins the clock to the new duration (a
    // playing entry keeps playing from there).
    bool set_duration(const std::string& prim_id, double duration_s);
    // The core reports a prim's autoplay / loop flags. Refuses
    // an unknown prim id. Silent (no event).
    bool set_autoplay(const std::string& prim_id, bool autoplay);
    bool set_loop(const std::string& prim_id, bool loop);

    // Advance every playing entry's clock by dt seconds.
    // Refuses a negative / non-finite dt (nothing advances).
    // An entry whose clock reaches a known duration ends:
    // loop off -> stopped at the duration, kEnded emitted;
    // loop on -> the clock wraps (possibly more than once for
    // a large dt) and playback continues, no event. Entries
    // with an unknown duration never end on a tick.
    bool tick(double dt_s);

    // The entry for a prim, or false when the prim carries no
    // media (no error set — an unmediaed prim is a normal
    // lookup miss). Refuses an invalid prim id (returns false,
    // sets last_error).
    bool media(const std::string& prim_id, MediaEntry* out) const;
    bool has_media(const std::string& prim_id) const;
    // Prim ids carrying media, id ascending.
    std::vector<std::string> media_ids() const;
    std::size_t count() const { return media_.size(); }
    // True when any entry is playing.
    bool any_playing() const;

    const std::vector<MediaEvent>& events() const { return events_; }
    const MediaConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(MediaEventKind kind);

private:
    // The entry for `prim_id`, or nullptr when none.
    MediaEntry* find_media(const std::string& prim_id);
    const MediaEntry* find_media(const std::string& prim_id) const;

    MediaConfig config_;
    mutable std::string last_error_;
    std::vector<MediaEvent> events_;

    std::map<std::string, MediaEntry> media_;  // prim id -> entry
};

}  // namespace lpoculus
