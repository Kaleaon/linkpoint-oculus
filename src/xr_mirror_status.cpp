// xr_mirror_status.cpp — M7 mirror-window status consolidation.
// See include/linkpoint_oculus/xr_mirror_status.h.
#include "linkpoint_oculus/xr_mirror_status.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {
// The comfort summary's turn half: "snap 45°" while snap
// turning (the angle is one of 15 / 30 / 45 / 90, so it prints
// as an integer), "smooth turn" while smooth turning.
std::string turn_summary(const ComfortSettings& comfort) {
    const ComfortSettingsValues& v = comfort.values();
    if (v.turn_mode == TurnMode::kSnap) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "snap %.0f°",
                      v.snap_turn_angle_deg);
        return buf;
    }
    return "smooth turn";
}
}  // namespace

std::string MirrorStatus::login_line(double now_s) {
    if (resumer_ != nullptr) {
        const std::string line = resumer_->status_line(now_s);
        if (!line.empty()) {
            return "login: " + line;
        }
        // A bad / backwards clock against the resumer: fall
        // through to the controller's state name rather than
        // inventing a line.
    }
    if (controller_ != nullptr) {
        return std::string("login: ") +
               LoginController::state_name(controller_->state());
    }
    return "login: no session";
}

std::string MirrorStatus::frame_line() const {
    if (timing_ == nullptr) {
        return "frame: no data";
    }
    return timing_->hud_line();
}

std::string MirrorStatus::boundary_line() const {
    if (boundary_ == nullptr) {
        return "boundary: no data";
    }
    return boundary_->status_line();
}

std::string MirrorStatus::idle_line(double now_s) const {
    if (idle_ == nullptr) {
        return "idle: no data";
    }
    return "idle: " + idle_->status_line(now_s);
}

std::string MirrorStatus::comfort_line() const {
    if (comfort_ == nullptr) {
        return "comfort: no data";
    }
    const ComfortSettingsValues& v = comfort_->values();
    // The vignette half: "off" at 0, its strength once on.
    std::string vignette = "off";
    if (v.vignette_strength > 0.0) {
        char strength[32];
        std::snprintf(strength, sizeof(strength), "%.2f",
                      v.vignette_strength);
        vignette = strength;
    }
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "comfort: %s, %s, %s, eye %.2f m, walk %.1f m/s, "
                  "vignette %s",
                  turn_summary(*comfort_).c_str(),
                  locomotion_mode_name(v.locomotion_mode),
                  v.seated ? "seated" : "standing",
                  comfort_->effective_eye_height_m(),
                  v.walk_speed_m_s, vignette.c_str());
    return buf;
}

std::string MirrorStatus::block(double now_s) {
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "bad clock";
        return "";
    }
    return login_line(now_s) + "\n" + frame_line() + "\n" +
           boundary_line() + "\n" + idle_line(now_s) + "\n" +
           comfort_line();
}

bool MirrorStatus::warning_active() const {
    if (boundary_ != nullptr && boundary_->warning_active()) {
        return true;
    }
    if (idle_ != nullptr && idle_->is_away()) {
        return true;
    }
    if (resumer_ != nullptr &&
        resumer_->state() == ResumeState::kFailed) {
        return true;
    }
    if (controller_ != nullptr) {
        const LoginController::State s = controller_->state();
        if (s == LoginController::State::kFailed ||
            s == LoginController::State::kNotLinked ||
            s == LoginController::State::kTosNotAccepted) {
            return true;
        }
    }
    return false;
}

}  // namespace lpoculus
