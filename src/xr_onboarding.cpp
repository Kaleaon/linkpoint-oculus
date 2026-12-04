// xr_onboarding.cpp — M7 first-run onboarding in VR (see
// xr_onboarding.h).
#include "linkpoint_oculus/xr_onboarding.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace lpoculus {

const char* onboarding_step_name(OnboardingStep step) {
    switch (step) {
        case OnboardingStep::kWelcome:
            return "welcome";
        case OnboardingStep::kTerms:
            return "terms";
        case OnboardingStep::kComfort:
            return "comfort";
        case OnboardingStep::kDone:
            return "done";
    }
    return "unknown";
}

UiPanel default_onboarding_panel(int panel_id) {
    UiPanel panel;
    panel.id = panel_id;
    panel.center[0] = 1.5;
    panel.center[1] = 0.0;
    panel.center[2] = 1.6;
    panel.orientation[0] = 0.0;
    panel.orientation[1] = 0.0;
    panel.orientation[2] = 0.0;
    panel.orientation[3] = 1.0;
    panel.width_m = kOnboardingWidthM;
    // Two rows on Welcome (Continue + Skip); refresh() grows
    // or shrinks it as the step changes.
    panel.height_m = 2.0 * kOnboardingRowHeightM;
    return panel;
}

const char* OnboardingFlow::event_name(OnboardingEventKind kind) {
    switch (kind) {
        case OnboardingEventKind::kStepChanged:
            return "step_changed";
        case OnboardingEventKind::kTermsAccepted:
            return "terms_accepted";
        case OnboardingEventKind::kSettingChanged:
            return "setting_changed";
        case OnboardingEventKind::kSkipped:
            return "skipped";
        case OnboardingEventKind::kCompleted:
            return "completed";
    }
    return "unknown";
}

std::string OnboardingFlow::default_onboarding_state_path() {
#if defined(_WIN32)
    const char* local = std::getenv("LOCALAPPDATA");
    if (local && *local) {
        return (std::filesystem::path(local) / "Linkpoint" /
                "onboarding_state.txt")
            .string();
    }
    return "onboarding_state.txt";
#else
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".local" / "share" /
                "linkpoint" / "onboarding_state.txt")
            .string();
    }
    return "onboarding_state.txt";
#endif
}

OnboardingFlow::OnboardingFlow(TosAcceptance* tos,
                               ComfortSettings* settings,
                               const char* grid_key,
                               const UiPanel& panel,
                               std::string state_path)
    : tos_(tos),
      settings_(settings),
      grid_key_(grid_key == nullptr ? "" : grid_key),
      state_path_(std::move(state_path)),
      panel_(panel) {
    if (tos_ == nullptr) {
        last_error_ = "tos record must not be null";
        return;
    }
    if (settings_ == nullptr) {
        last_error_ = "settings must not be null";
        return;
    }
    if (is_blank(grid_key)) {
        last_error_ = "grid key must not be blank";
        return;
    }
    if (!valid_ui_panel(panel_)) {
        last_error_ = "invalid panel";
        return;
    }
    valid_ = true;
    load();
    refresh();
}

OnboardingFlow::OnboardingFlow(TosAcceptance* tos,
                               ComfortSettings* settings,
                               const char* grid_key,
                               std::string state_path)
    : OnboardingFlow(tos, settings, grid_key,
                     default_onboarding_panel(), std::move(state_path)) {}

int OnboardingFlow::row_count_for_step(OnboardingStep step) {
    switch (step) {
        case OnboardingStep::kWelcome:
            return 2;
        case OnboardingStep::kTerms:
            return 2;
        case OnboardingStep::kComfort:
            return 5;
        case OnboardingStep::kDone:
            return 1;
    }
    return 0;
}

int OnboardingFlow::row_count() const {
    if (!valid_) return 0;
    return row_count_for_step(step_);
}

int OnboardingFlow::row_at(double v) const {
    const int count = row_count();
    if (count == 0) return -1;
    if (!std::isfinite(v) || v < 0.0 || v > 1.0) return -1;
    // Rows run top to bottom as v runs 1 to 0: row 0 is v in
    // ((count-1)/count, 1], the last row is v in [0, 1/count).
    // A click exactly on a boundary belongs to the row below
    // it — the same convention as the settings, logout, and
    // teleport panels. The +1e-9 is load-bearing: 1.0 - 0.8 is
    // 0.19999999999999996 in binary floating point, so
    // (1.0 - 0.8) * 5 lands just under 1.0 and would map a
    // click exactly on the 4/5 boundary to the row above it
    // instead of the row below; the epsilon (1e-10 m on the
    // panel at most) puts exact decimal boundaries back on
    // their documented row.
    int row = static_cast<int>((1.0 - v) * count + 1e-9);
    if (row >= count) row = count - 1;
    return row;
}

std::string OnboardingFlow::row_label(int row) const {
    if (!valid_ || row < 0 || row >= row_count()) return "";
    switch (step_) {
        case OnboardingStep::kWelcome:
            return row == 0 ? "Continue" : "Skip onboarding";
        case OnboardingStep::kTerms:
            return row == 0 ? "I accept the Terms of Service" : "Back";
        case OnboardingStep::kComfort: {
            const ComfortSettingsValues& v = settings_->values();
            switch (row) {
                case 0:
                    return std::string("Turn mode: ") +
                           turn_mode_name(v.turn_mode);
                case 1:
                    return std::string("Locomotion: ") +
                           locomotion_mode_name(v.locomotion_mode);
                case 2:
                    return v.seated ? "Posture: seated"
                                    : "Posture: standing";
                case 3:
                    return "Continue";
                case 4:
                    return "Back";
                default:
                    return "";
            }
        }
        case OnboardingStep::kDone:
            return "Finish";
    }
    return "";
}

OnboardingStep OnboardingFlow::next_step(OnboardingStep from) const {
    switch (from) {
        case OnboardingStep::kWelcome:
            // The Terms step is skipped when this grid's ToS is
            // already accepted — never ask twice.
            return tos_->tos_accepted(grid_key_.c_str())
                       ? OnboardingStep::kComfort
                       : OnboardingStep::kTerms;
        case OnboardingStep::kTerms:
            return OnboardingStep::kComfort;
        case OnboardingStep::kComfort:
            return OnboardingStep::kDone;
        case OnboardingStep::kDone:
            return OnboardingStep::kDone;
    }
    return OnboardingStep::kDone;
}

OnboardingStep OnboardingFlow::previous_step(OnboardingStep from) const {
    switch (from) {
        case OnboardingStep::kWelcome:
            return OnboardingStep::kWelcome;
        case OnboardingStep::kTerms:
            return OnboardingStep::kWelcome;
        case OnboardingStep::kComfort:
            // Back from Comfort retraces the path actually
            // walked: Terms when the step was shown this run,
            // Welcome when it was skipped for an already
            // accepted grid.
            return visited_terms_ ? OnboardingStep::kTerms
                                  : OnboardingStep::kWelcome;
        case OnboardingStep::kDone:
            return OnboardingStep::kComfort;
    }
    return OnboardingStep::kWelcome;
}

void OnboardingFlow::go_to_step(OnboardingStep step) {
    step_ = step;
    if (step_ == OnboardingStep::kTerms) visited_terms_ = true;
    panel_.height_m =
        static_cast<double>(row_count()) * kOnboardingRowHeightM;
    OnboardingEvent event;
    event.kind = OnboardingEventKind::kStepChanged;
    event.name = onboarding_step_name(step);
    event.value = static_cast<double>(static_cast<int>(step));
    events_.push_back(event);
}

void OnboardingFlow::refresh() {
    if (!valid_) return;
    // The ToS may have been accepted elsewhere (the mirror
    // checkbox) while the flow sat on the Terms step — the
    // wearer is never asked to accept twice, so walk on
    // silently. refresh() emits no events: it is a
    // re-evaluation, not a click.
    if (step_ == OnboardingStep::kTerms &&
        tos_->tos_accepted(grid_key_.c_str())) {
        step_ = OnboardingStep::kComfort;
    }
    panel_.height_m =
        static_cast<double>(row_count()) * kOnboardingRowHeightM;
}

bool OnboardingFlow::start() {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid flow";
        return false;
    }
    if (completed_) {
        last_error_ = "onboarding already complete";
        return false;
    }
    step_ = OnboardingStep::kWelcome;
    visited_terms_ = false;
    visible_ = true;
    refresh();
    return true;
}

bool OnboardingFlow::set_grid_key(const char* grid_key) {
    if (is_blank(grid_key)) {
        last_error_ = "grid key must not be blank";
        return false;
    }
    if (grid_key_ == grid_key) return true;
    grid_key_ = grid_key;
    // A new grid restarts the walkthrough at Welcome — the
    // Terms step reappears when that grid's ToS is not
    // accepted. The completion record is per-app and is
    // untouched; a completed flow stays completed.
    step_ = OnboardingStep::kWelcome;
    visited_terms_ = false;
    refresh();
    return true;
}

const char* OnboardingFlow::terms_url() const {
    if (!valid_) return "";
    // Qualified: the member name hides the free function of
    // the same name from tos_acceptance.h.
    return ::lpoculus::terms_url(grid_key_.c_str());
}

void OnboardingFlow::forward_setting_events() {
    for (const ComfortEvent& e : settings_->events()) {
        OnboardingEvent event;
        event.kind = OnboardingEventKind::kSettingChanged;
        event.name = e.setting;
        event.value = e.value;
        events_.push_back(event);
    }
}

bool OnboardingFlow::apply_row(int row) {
    switch (step_) {
        case OnboardingStep::kWelcome:
            if (row == 0) {
                // Continue: walk on (skipping Terms when the
                // grid's ToS is already accepted).
                go_to_step(next_step(step_));
                return true;
            }
            // Skip: close the flow without completing it.
            visible_ = false;
            {
                OnboardingEvent event;
                event.kind = OnboardingEventKind::kSkipped;
                events_.push_back(event);
            }
            return true;
        case OnboardingStep::kTerms:
            if (row == 0) {
                // Accept: record it in the ToS record — the
                // same record the mirror-window checkbox
                // writes, so the login gate then passes.
                tos_->set_tos_accepted(grid_key_.c_str(), true);
                OnboardingEvent event;
                event.kind = OnboardingEventKind::kTermsAccepted;
                event.name = grid_key_;
                event.value = 1.0;
                events_.push_back(event);
                go_to_step(next_step(step_));
                return true;
            }
            go_to_step(previous_step(step_));
            return true;
        case OnboardingStep::kComfort: {
            const ComfortSettingsValues& v = settings_->values();
            switch (row) {
                case 0: {
                    const TurnMode next =
                        v.turn_mode == TurnMode::kSnap
                            ? TurnMode::kSmooth
                            : TurnMode::kSnap;
                    if (!settings_->set_turn_mode(next)) {
                        last_error_ = settings_->last_error();
                        return false;
                    }
                    forward_setting_events();
                    return true;
                }
                case 1: {
                    const LocomotionMode next =
                        v.locomotion_mode == LocomotionMode::kSmooth
                            ? LocomotionMode::kTeleport
                            : LocomotionMode::kSmooth;
                    if (!settings_->set_locomotion_mode(next)) {
                        last_error_ = settings_->last_error();
                        return false;
                    }
                    forward_setting_events();
                    return true;
                }
                case 2:
                    if (!settings_->set_seated(!v.seated)) {
                        last_error_ = settings_->last_error();
                        return false;
                    }
                    forward_setting_events();
                    return true;
                case 3:
                    go_to_step(next_step(step_));
                    return true;
                case 4:
                    go_to_step(previous_step(step_));
                    return true;
                default:
                    last_error_ = "row out of range";
                    return false;
            }
        }
        case OnboardingStep::kDone:
            // Finish: write the completion record and close.
            completed_ = true;
            save();
            visible_ = false;
            {
                OnboardingEvent event;
                event.kind = OnboardingEventKind::kCompleted;
                events_.push_back(event);
            }
            return true;
    }
    last_error_ = "row out of range";
    return false;
}

bool OnboardingFlow::handle_click(double u, double v) {
    events_.clear();
    if (!valid_) {
        last_error_ = "invalid flow";
        return false;
    }
    if (!visible_) {
        last_error_ = "flow is hidden";
        return false;
    }
    if (!std::isfinite(u) || !std::isfinite(v)) {
        last_error_ = "click coordinates must be finite";
        return false;
    }
    const int row = row_at(v);
    if (row < 0) {
        last_error_ = "click v outside the panel";
        return false;
    }
    return apply_row(row);
}

bool OnboardingFlow::handle_ui_event(const UiEvent& event) {
    if (!valid_) {
        last_error_ = "invalid flow";
        return false;
    }
    if (event.kind != UiEventKind::kClick) return false;
    if (event.panel_id != panel_.id) return false;
    return handle_click(event.u, event.v);
}

void OnboardingFlow::load() {
    if (state_path_.empty()) return;
    std::ifstream in(state_path_);
    if (!in) return;  // missing file starts incomplete — not an error
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;  // malformed
        if (line.substr(0, eq) == "done" &&
            line.substr(eq + 1) == "1") {
            completed_ = true;
        }
    }
}

void OnboardingFlow::save() {
    if (state_path_.empty()) return;  // in-memory only
    std::ofstream out(state_path_, std::ios::trunc);
    if (!out) return;  // a failed write leaves the in-memory flag;
                      // the next load simply starts incomplete
    out << "done=1\n";
}

}  // namespace lpoculus
