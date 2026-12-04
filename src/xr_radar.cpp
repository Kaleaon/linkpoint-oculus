// xr_radar.cpp — M8 nearby radar (see xr_radar.h).
#include "linkpoint_oculus/xr_radar.h"

#include <algorithm>
#include <cmath>

#include "linkpoint_oculus/xr_math.h"

namespace lpoculus {

namespace {
// A ground-plane direction shorter than this has no facing
// to measure a bearing against (the wearer looking straight
// up or down).
constexpr double kMinGroundForward = 1e-6;
// A contact closer than this in the ground plane sits on the
// wearer: bearing 0, distance 0.
constexpr double kMinGroundDistance = 1e-9;
// The roster cap is at most 512 (valid_social_config), so
// asking nearest() for 512 ids enumerates the whole roster.
constexpr std::size_t kRosterEnumerateLimit = 512;

bool finite_position(const double v[3]) {
    return v != nullptr && finite3(v);
}

bool finite_orientation(const double q[4]) {
    return q != nullptr && std::isfinite(q[0]) && std::isfinite(q[1]) &&
           std::isfinite(q[2]) && std::isfinite(q[3]);
}

}  // namespace

const char* radar_contact_kind_name(RadarContactKind kind) {
    switch (kind) {
        case RadarContactKind::kAvatar:
            return "avatar";
        case RadarContactKind::kLandmark:
            return "landmark";
    }
    return "unknown";
}

bool valid_radar_config(const RadarConfig& cfg) {
    return cfg.max_range_m > 0.0 && cfg.max_range_m <= 1000.0 &&
           cfg.max_contacts >= 1 && cfg.max_contacts <= 512;
}

bool NearbyRadar::refresh(const double head_position[3],
                          const double head_orientation[4]) {
    if (!valid_) {
        last_error_ = "radar is not valid";
        return false;
    }
    if (!finite_position(head_position)) {
        last_error_ = "head position must be finite";
        return false;
    }
    if (!finite_orientation(head_orientation)) {
        last_error_ = "head orientation must be finite";
        return false;
    }
    if (!valid_radar_config(config_)) {
        last_error_ = "invalid radar config";
        return false;
    }

    // Facing-relative frame, projected onto the ground plane:
    // forward = q*(1,0,0), right = q*(0,1,0), z dropped.
    // rotate_vector normalises q first, so a zero-norm
    // quaternion reads as the identity, never a crash.
    const double kX[3] = {1.0, 0.0, 0.0};
    const double kY[3] = {0.0, 1.0, 0.0};
    double forward[3] = {0.0, 0.0, 0.0};
    double right[3] = {0.0, 0.0, 0.0};
    if (!rotate_vector(head_orientation, kX, forward) ||
        !rotate_vector(head_orientation, kY, right)) {
        last_error_ = "head orientation could not be rotated";
        return false;
    }
    const double fwd_len = std::hypot(forward[0], forward[1]);
    const double right_len = std::hypot(right[0], right[1]);
    if (fwd_len < kMinGroundForward || right_len < kMinGroundForward) {
        last_error_ =
            "head forward has no ground-plane direction (looking up/down)";
        return false;
    }
    // Unit ground-plane axes; the forward axis is the bearing
    // reference, the right axis its sign.
    const double fwd_x = forward[0] / fwd_len;
    const double fwd_y = forward[1] / fwd_len;
    const double right_x = right[0] / right_len;
    const double right_y = right[1] / right_len;

    // Score every contact, then sort by the unclamped ground
    // distance and clamp for the list. Sorting before clamping
    // keeps two contacts past the range in true-distance order
    // instead of tying at the ring edge.
    std::vector<Scored> scored;

    // Avatars: enumerate the roster through nearest() (its
    // 3D ordering is irrelevant here — the radar re-sorts by
    // ground distance), then read each record back.
    std::vector<std::string> ids;
    if (!roster_->nearest(kRosterEnumerateLimit, head_position, &ids)) {
        last_error_ = roster_->last_error();
        return false;
    }
    for (const std::string& id : ids) {
        AvatarPresence presence;
        if (!roster_->get(id, &presence)) continue;
        const double dx = presence.position[0] - head_position[0];
        const double dy = presence.position[1] - head_position[1];
        const double ground = std::hypot(dx, dy);
        Scored item;
        item.contact.kind = RadarContactKind::kAvatar;
        item.contact.id = presence.agent_id;
        item.contact.name = presence.display_name;
        item.contact.speaking = presence.speaking;
        item.contact.muted = roster_->is_muted(presence.agent_id);
        if (ground < kMinGroundDistance) {
            item.contact.bearing_rad = 0.0;
        } else {
            item.contact.bearing_rad =
                std::atan2(dx * right_x + dy * right_y,
                           dx * fwd_x + dy * fwd_y);
        }
        item.contact.distance_m =
            std::min(ground, config_.max_range_m);
        item.raw_distance_m = ground;
        scored.push_back(std::move(item));
    }

    // Landmarks: the store lists them by name; the radar
    // re-sorts by ground distance like everything else.
    for (const Landmark& landmark : store_->landmarks()) {
        const double dx = landmark.position[0] - head_position[0];
        const double dy = landmark.position[1] - head_position[1];
        const double ground = std::hypot(dx, dy);
        Scored item;
        item.contact.kind = RadarContactKind::kLandmark;
        item.contact.id = landmark.id;
        item.contact.name = landmark.name;
        item.contact.speaking = false;
        item.contact.muted = false;
        if (ground < kMinGroundDistance) {
            item.contact.bearing_rad = 0.0;
        } else {
            item.contact.bearing_rad =
                std::atan2(dx * right_x + dy * right_y,
                           dx * fwd_x + dy * fwd_y);
        }
        item.contact.distance_m =
            std::min(ground, config_.max_range_m);
        item.raw_distance_m = ground;
        scored.push_back(std::move(item));
    }

    std::sort(scored.begin(), scored.end(),
              [](const Scored& a, const Scored& b) {
                  if (a.raw_distance_m != b.raw_distance_m) {
                      return a.raw_distance_m < b.raw_distance_m;
                  }
                  return a.contact.id < b.contact.id;
              });
    contacts_.clear();
    for (std::size_t i = 0; i < scored.size() && i < config_.max_contacts;
         ++i) {
        contacts_.push_back(std::move(scored[i].contact));
    }
    return true;
}

}  // namespace lpoculus
