// xr_social.h — M4 social presence: nearby avatars, name tags,
// speaking indicators, local mute.
//
// The first M4 chunk, and the logic half of it: the shell-side
// presence state the core will feed. The roster owns one record
// per nearby avatar and turns a stream of presence updates into
// events the frame loop and the Filament leg consume:
//   * presence — agent id + display name + world position,
//     refreshed by update_presence(); a record that has not been
//     refreshed within stale_after_s is pruned as left;
//   * speaking — voice level (0..1) with hysteresis: speaking
//     starts when the level reaches speaking_on_level and stops
//     only after speaking_release_frames consecutive updates below
//     speaking_off_level, so a voice packet gap never flickers
//     the indicator;
//   * name tags — the anchor above an avatar's head, and whether
//     the tag is visible from the wearer's head pose (in range
//     and inside the tag half-FOV);
//   * local mute — a per-agent mute set held in the shell. A
//     muted avatar never speaks (its speaking state is forced
//     off, with a speaking-stopped event if it was speaking) and
//     stays muted if it leaves and comes back. This is LOCAL
//     only: the grid-synced mute list is a linkpoint-base
//     follow-up, and the shell invents no mute protocol.
// Nothing here calls OpenXR, nothing renders, and nothing talks
// to the grid: no lp_* presence / voice / mute surface exists in
// linkpoint-base yet — the roster is the shell-side state the
// core calls will feed when that surface lands (follow-up, not a
// blocker). All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves the
// real presence feed.
// Coordinates follow the xr_math seam: SL world, z-up, metres.
// now_s is a monotonic caller clock in seconds (frame index /
// seconds since login both work); it must never go backwards for
// a record that already exists.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lpoculus {

// --- One nearby avatar ------------------------------------------------
// agent_id is the SL agent UUID as handed over by the core; the
// roster does not invent or validate its format, only that it is
// non-empty (<= 128 chars). display_name is non-empty (<= 128
// chars). position is SL world, z-up, metres, feet on the ground
// plane. voice_level is 0..1. `speaking` is roster-owned: callers
// pass it as false and read it back from get(); the roster sets
// it from the voice level and the hysteresis. last_seen_s is
// roster-owned too — the roster stamps it from update_presence's
// now_s.
struct AvatarPresence {
    std::string agent_id;
    std::string display_name;
    double position[3] = {0.0, 0.0, 0.0};
    double voice_level = 0.0;   // 0..1, input
    bool speaking = false;      // roster-owned output
    double last_seen_s = 0.0;   // roster-owned output
};

// agent_id non-empty (<= 128), display_name non-empty (<= 128),
// position finite, voice_level in [0, 1].
bool valid_avatar_presence(const AvatarPresence& presence);

// --- Roster tuning ----------------------------------------------------
struct SocialConfig {
    double stale_after_s = 10.0;        // refresh gap that means "left"
    double speaking_on_level = 0.3;     // level that starts speaking
    double speaking_off_level = 0.1;    // level below which the release counts
    int speaking_release_frames = 5;    // consecutive below-off updates to stop
    double nametag_max_distance_m = 32.0;  // tags past this are hidden
    double nametag_head_height_m = 0.35;   // tag anchor above the feet position
    double nametag_half_fov_rad = 0.9;     // tag must be inside this half-angle
    std::size_t max_avatars = 64;       // roster cap; new arrivals past it refuse
};

// stale_after_s in (0, 3600], 0 <= off < on <= 1, release frames
// in [1, 60], tag distance in (0, 1000], head height in (0, 2],
// half-FOV in (0, pi/2), max_avatars in [1, 512].
bool valid_social_config(const SocialConfig& cfg);

// --- Roster events ----------------------------------------------------
// One call's events, in order: arrived, then speaking started /
// stopped for that update; on remove / prune, speaking stopped
// (when speaking) then left.
enum class SocialEventKind : int32_t {
    kAvatarArrived = 0,
    kAvatarLeft = 1,
    kSpeakingStarted = 2,
    kSpeakingStopped = 3,
};

struct SocialEvent {
    SocialEventKind kind = SocialEventKind::kAvatarArrived;
    std::string agent_id;
};

// --- Nearby-avatar roster ---------------------------------------------
// Owns the presence records, the speaking hysteresis, the name-tag
// geometry and the local mute set. update_presence() is called
// whenever the core reports an avatar (once per frame for avatars
// in range is fine); prune_stale() is called once per frame with
// the same clock. events() returns this call's events after any
// mutating call.
class SocialRoster {
public:
    explicit SocialRoster(const SocialConfig& config = SocialConfig())
        : config_(config) {}

    // Add or refresh one avatar's record. A new id emits
    // kAvatarArrived; a refresh updates the name / position /
    // voice level and stamps last_seen_s = now_s. Speaking
    // transitions follow the hysteresis and emit their events.
    // Refuses an invalid record, a bad config, now_s < 0 /
    // non-finite, now_s earlier than the record's last_seen_s, or
    // a new id when the roster is at max_avatars — leaving the
    // roster untouched and setting last_error.
    bool update_presence(const AvatarPresence& presence, double now_s);

    // Remove one avatar. Emits kSpeakingStopped first when it was
    // speaking, then kAvatarLeft. Returns false (no event) when
    // the id is not listed. A muted id stays muted.
    bool remove_presence(const std::string& agent_id);

    // Drop every record whose now_s - last_seen_s exceeds
    // stale_after_s; returns how many were dropped. Emits
    // kSpeakingStopped + kAvatarLeft per dropped avatar. Refuses
    // a bad config or now_s < 0 / non-finite (returns 0, sets
    // last_error).
    std::size_t prune_stale(double now_s);

    // Copy of one record, or false when the id is not listed.
    bool get(const std::string& agent_id, AvatarPresence* out) const;
    bool has(const std::string& agent_id) const;
    std::size_t count() const { return entries_.size(); }

    // Agent ids sorted by distance from `from`, nearest first,
    // at most `limit` of them. Refuses NULL / non-finite `from`,
    // a bad config, or limit == 0.
    bool nearest(std::size_t limit, const double from[3],
                 std::vector<std::string>* out) const;

    // Name-tag anchor for one avatar: its position + head height
    // on +Z. Refuses NULL out or an unknown id.
    bool nametag_anchor(const std::string& agent_id, double out[3]) const;

    // Whether the avatar's name tag is visible from the wearer's
    // head pose: the anchor is within nametag_max_distance_m and
    // inside nametag_half_fov_rad of the head forward (from
    // head_orientation, xr_math forward = q*(1,0,0)). Refuses
    // NULL / non-finite head args or an unknown id.
    bool nametag_visible(const std::string& agent_id,
                         const double head_position[3],
                         const double head_orientation[4],
                         bool* out) const;

    // The same visibility test at an explicit distance cutoff
    // (max_distance_m in (0, 1000], finite) instead of the
    // config's nametag_max_distance_m — the M10.7 name-tag
    // options' cutoff. nametag_visible() above is this call
    // with the config's distance.
    bool nametag_visible_at(const std::string& agent_id,
                            const double head_position[3],
                            const double head_orientation[4],
                            double max_distance_m,
                            bool* out) const;

    // Local mute set. mute() on an already-muted id returns
    // false (no event); muting a speaking avatar emits
    // kSpeakingStopped and forces its speaking off. A muted
    // avatar's voice level is ignored by update_presence — it
    // never speaks while muted. unmute() on an unmuted id
    // returns false. Mute survives remove_presence / prune.
    bool mute(const std::string& agent_id);
    bool unmute(const std::string& agent_id);
    bool is_muted(const std::string& agent_id) const;
    // Copy of the muted agent ids, in the order they were
    // muted (the mute set's own order — the M9.3 mute panel
    // re-sorts by display name for display). Returns false
    // when `out` is null (leaves `out` alone).
    bool muted_ids(std::vector<std::string>* out) const;
    std::size_t muted_count() const { return muted_.size(); }

    // How many listed avatars are speaking right now
    // (roster-owned speaking state, after the hysteresis).
    // Muted avatars never speak, so they never count; a
    // speaking avatar that leaves stops counting.
    std::size_t speaking_count() const {
        std::size_t n = 0;
        for (const Entry& entry : entries_) {
            if (entry.presence.speaking) ++n;
        }
        return n;
    }

    const std::vector<SocialEvent>& events() const { return events_; }
    const SocialConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

    static const char* event_name(SocialEventKind kind);

private:
    struct Entry {
        AvatarPresence presence;
        int below_off_frames = 0;  // consecutive updates below off level
    };

    Entry* find_entry(const std::string& agent_id);
    const Entry* find_entry(const std::string& agent_id) const;
    // Shared removal path for remove_presence / prune_stale:
    // emits the speaking-stopped + left events and erases the
    // entry. The mute set is NOT touched.
    void erase_entry(std::vector<Entry>::iterator it);
    // Applies one voice-level update to an entry's speaking state
    // (hysteresis), emitting events. A muted avatar never speaks.
    void apply_voice(Entry& entry, double voice_level);

    SocialConfig config_;
    mutable std::string last_error_;
    std::vector<Entry> entries_;
    std::vector<std::string> muted_;
    std::vector<SocialEvent> events_;
};

}  // namespace lpoculus
