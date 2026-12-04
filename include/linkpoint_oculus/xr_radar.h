// xr_radar.h — M8 nearby radar: the roster + landmarks as
// bearings and distances around the wearer.
//
// The M8.2 logic half: the wearer is in a headset and cannot
// glance at a desktop, so the shell has to tell them what is
// around them and where it is, without a panel open. The radar
// reads the two things the shell already holds — the M4
// SocialRoster (nearby avatars) and the M5.5 LandmarkStore
// (the wearer's named places) — and turns them into one
// nearest-first contact list, each contact a facing-relative
// bearing and a ground-plane distance from the rig's head
// pose:
//   * bearing — radians in (-pi, pi], 0 = straight ahead,
//     positive = to the right (the wearer's right, from the
//     head orientation: forward = q*(1,0,0), right =
//     q*(0,1,0), both projected onto the ground plane). A
//     contact at the wearer's own x,y has bearing 0.
//   * distance — ground-plane metres (z ignored: a radar is
//     a top-down view), clamped to max_range_m, so a contact
//     at or beyond the range sits on the ring edge instead of
//     off the display. Ordering is nearest first by the
//     UNCLAMPED ground distance, so two contacts past the
//     range still order by how far they really are; ties
//     break by id.
//   * avatars carry their speaking state and local mute
//     state from the roster; landmarks carry speaking false
//     and muted false.
//   * max_contacts caps the list (nearest first win);
//     the cap is a display limit, not a roster limit — the
//     radar never drops a near contact for a far one.
// refresh() rebuilds the list from the live roster and store,
// so an avatar that moved, left, or was muted, and a landmark
// added or removed, all show up on the next refresh; the app
// calls refresh() once per frame with the rig's head pose.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the roster and the store are the app's,
// held as non-owning pointers, and the radar reads them only.
// The roster's staleness prune is the app's job (prune_stale
// once per frame) — the radar lists whatever the roster
// currently holds. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real headset. The Filament leg that draws the
// radar ring is Windows-gated. Coordinates follow the xr_math
// seam: SL world, z-up, metres.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "linkpoint_oculus/xr_search.h"
#include "linkpoint_oculus/xr_social.h"

namespace lpoculus {

// --- Contact kinds ----------------------------------------------------
// kAvatar: a nearby avatar from the M4 roster. kLandmark: a
// stored landmark from the M5.5 store.
enum class RadarContactKind : int {
    kAvatar = 0,
    kLandmark = 1,
};

const char* radar_contact_kind_name(RadarContactKind kind);

// --- Radar tuning -----------------------------------------------------
struct RadarConfig {
    double max_range_m = 64.0;      // ring edge; distances clamp here
    std::size_t max_contacts = 32;  // contacts listed, nearest first
};

// max_range_m in (0, 1000], max_contacts in [1, 512].
bool valid_radar_config(const RadarConfig& cfg);

// --- One radar contact ------------------------------------------------
// id is the avatar's agent id or the landmark's id; name is
// the display name (avatar) or the landmark name. bearing_rad
// is facing-relative in (-pi, pi], 0 = ahead, positive = to
// the right. distance_m is the ground-plane distance clamped
// to max_range_m. speaking / muted come from the roster for
// avatars and are false for landmarks.
struct RadarContact {
    RadarContactKind kind = RadarContactKind::kAvatar;
    std::string id;
    std::string name;
    double bearing_rad = 0.0;
    double distance_m = 0.0;
    bool speaking = false;
    bool muted = false;
};

// --- Nearby radar -----------------------------------------------------
// Owns the contact list; the roster and the store are the
// app's, held as non-owning pointers. refresh() rebuilds the
// list from the live roster + store at the given head pose.
// A refused refresh leaves the contact list alone and sets
// last_error.
class NearbyRadar {
public:
    NearbyRadar(SocialRoster* roster, LandmarkStore* store,
                const RadarConfig& config = RadarConfig())
        : roster_(roster), store_(store), config_(config) {
        valid_ = roster_ != nullptr && store_ != nullptr &&
                 valid_radar_config(config_);
    }

    // True when built on a live roster, a live store, and a
    // valid config. False radars refuse every refresh.
    bool is_valid() const { return valid_; }

    // The current contacts, nearest first. Empty before the
    // first refresh.
    const std::vector<RadarContact>& contacts() const { return contacts_; }
    std::size_t count() const { return contacts_.size(); }

    // Rebuild the contact list from the live roster + store
    // at this head pose (the rig's head_pose() output: feet
    // + eye height, yaw as a quaternion about +Z — or the
    // tracked HMD pose the frame loop applies on top of it).
    // Refuses a null / non-finite head position or
    // orientation, an invalid radar, a bad config, or a head
    // orientation whose forward projects to ~nothing on the
    // ground plane (the wearer looking straight up or down
    // has no facing to measure a bearing against) — leaving
    // the contact list alone.
    bool refresh(const double head_position[3],
                 const double head_orientation[4]);

    SocialRoster* roster() const { return roster_; }
    LandmarkStore* store() const { return store_; }
    const RadarConfig& config() const { return config_; }
    const std::string& last_error() const { return last_error_; }

private:
    // One scored contact before clamping: the unclamped
    // ground distance is the sort key; the clamped distance
    // is what the list carries.
    struct Scored {
        RadarContact contact;
        double raw_distance_m = 0.0;
    };

    SocialRoster* roster_ = nullptr;
    LandmarkStore* store_ = nullptr;
    RadarConfig config_;
    bool valid_ = false;
    std::vector<RadarContact> contacts_;
    std::string last_error_;
};

}  // namespace lpoculus
