// xr_typing.cpp — M9 typing indicator (see xr_typing.h).
#include "linkpoint_oculus/xr_typing.h"

#include <cmath>
#include <cstdio>

namespace lpoculus {

namespace {

// Agent ids and display names follow the chat log / roster
// rules: non-empty, at most 128 chars. The indicator does
// not invent or validate the UUID format, only the shape.
bool valid_typing_id(const std::string& id) {
    return !id.empty() && id.size() <= 128;
}

}  // namespace

bool valid_typing_config(const TypingConfig& cfg) {
    return std::isfinite(cfg.local_idle_after_s) &&
           cfg.local_idle_after_s > 0.0 && cfg.local_idle_after_s <= 60.0 &&
           std::isfinite(cfg.remote_timeout_s) &&
           cfg.remote_timeout_s > 0.0 && cfg.remote_timeout_s <= 3600.0 &&
           cfg.max_typers >= 1 && cfg.max_typers <= 512;
}

const char* TypingIndicator::event_name(TypingEventKind kind) {
    switch (kind) {
        case TypingEventKind::kTypingStarted:
            return "typing_started";
        case TypingEventKind::kTypingStopped:
            return "typing_stopped";
        case TypingEventKind::kTypingExpired:
            return "typing_expired";
    }
    return "unknown";
}

bool TypingIndicator::note_local_activity(bool draft_non_empty,
                                          double now_s) {
    events_.clear();
    if (!valid_typing_config(config_)) {
        last_error_ = "invalid typing config";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    local_draft_non_empty_ = draft_non_empty;
    local_last_keystroke_s_ = now_s;
    has_local_keystroke_ = true;
    last_now_s_ = now_s;
    has_clock_ = true;
    return true;
}

bool TypingIndicator::note_local_keystroke(const VrKeyboard& keyboard,
                                           double now_s) {
    return note_local_activity(!keyboard.empty(), now_s);
}

bool TypingIndicator::local_typing(double now_s) const {
    if (!has_local_keystroke_ || !local_draft_non_empty_) {
        return false;
    }
    if (!std::isfinite(now_s) || now_s < local_last_keystroke_s_) {
        return false;
    }
    // Inclusive boundary: exactly at the idle time the wearer
    // still counts as typing, like the chat bubble lifetime.
    return now_s - local_last_keystroke_s_ <= config_.local_idle_after_s;
}

bool TypingIndicator::set_remote_typing(const std::string& agent_id,
                                        const std::string& display_name,
                                        double now_s) {
    events_.clear();
    if (!valid_typing_id(agent_id) || !valid_typing_id(display_name)) {
        last_error_ = "invalid agent id or display name";
        return false;
    }
    if (!valid_typing_config(config_)) {
        last_error_ = "invalid typing config";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    RemoteTyper* existing = find_typer(agent_id);
    if (existing != nullptr) {
        // A refresh: the name is whatever the core last said,
        // and the last-report time moves. No event — the avatar
        // was already typing.
        existing->display_name = display_name;
        existing->last_report_s = now_s;
        last_now_s_ = now_s;
        has_clock_ = true;
        return true;
    }
    if (typers_.size() >= config_.max_typers) {
        last_error_ = "typing cap reached";
        return false;
    }
    typers_.push_back(
        RemoteTyper{agent_id, display_name, now_s});
    last_now_s_ = now_s;
    has_clock_ = true;
    events_.push_back(TypingEvent{TypingEventKind::kTypingStarted,
                                  agent_id, now_s});
    return true;
}

bool TypingIndicator::clear_remote_typing(const std::string& agent_id,
                                          double now_s) {
    events_.clear();
    if (!valid_typing_config(config_)) {
        last_error_ = "invalid typing config";
        return false;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return false;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    last_now_s_ = now_s;
    has_clock_ = true;
    for (auto it = typers_.begin(); it != typers_.end(); ++it) {
        if (it->agent_id == agent_id) {
            typers_.erase(it);
            events_.push_back(TypingEvent{TypingEventKind::kTypingStopped,
                                          agent_id, now_s});
            return true;
        }
    }
    return false;
}

std::size_t TypingIndicator::prune(double now_s) {
    events_.clear();
    if (!valid_typing_config(config_)) {
        last_error_ = "invalid typing config";
        return 0;
    }
    if (!std::isfinite(now_s)) {
        last_error_ = "time must be finite";
        return 0;
    }
    if (has_clock_ && now_s < last_now_s_) {
        last_error_ = "clock moved backwards";
        return 0;
    }
    last_now_s_ = now_s;
    has_clock_ = true;
    std::size_t dropped = 0;
    for (auto it = typers_.begin(); it != typers_.end();) {
        // Exclusive boundary: exactly at the timeout the
        // record still lives, like the roster's stale prune.
        if (now_s - it->last_report_s > config_.remote_timeout_s) {
            const double expiry_s = it->last_report_s + config_.remote_timeout_s;
            events_.push_back(TypingEvent{TypingEventKind::kTypingExpired,
                                          it->agent_id, expiry_s});
            it = typers_.erase(it);
            ++dropped;
        } else {
            ++it;
        }
    }
    return dropped;
}

bool TypingIndicator::is_typing(const std::string& agent_id,
                                double now_s) const {
    const RemoteTyper* typer = find_typer(agent_id);
    if (typer == nullptr) {
        return false;
    }
    return live_at(*typer, now_s);
}

std::size_t TypingIndicator::remote_count(double now_s) const {
    std::size_t count = 0;
    for (const RemoteTyper& typer : typers_) {
        if (live_at(typer, now_s)) {
            ++count;
        }
    }
    return count;
}

std::vector<std::string> TypingIndicator::typing_ids(double now_s) const {
    std::vector<std::string> ids;
    for (const RemoteTyper& typer : typers_) {
        if (live_at(typer, now_s)) {
            ids.push_back(typer.agent_id);
        }
    }
    return ids;
}

std::string TypingIndicator::typing_line(double now_s) const {
    // Names in first-reported order, "You" first when the
    // wearer is typing.
    std::vector<std::string> names;
    if (local_typing(now_s)) {
        names.push_back("You");
    }
    for (const RemoteTyper& typer : typers_) {
        if (live_at(typer, now_s)) {
            names.push_back(typer.display_name);
        }
    }
    if (names.empty()) {
        return "";
    }
    if (names.size() == 1) {
        char buffer[256];
        if (local_typing(now_s)) {
            std::snprintf(buffer, sizeof(buffer), "You are typing…");
        } else {
            std::snprintf(buffer, sizeof(buffer), "%s is typing…",
                          names[0].c_str());
        }
        return buffer;
    }
    if (names.size() == 2) {
        char buffer[512];
        std::snprintf(buffer, sizeof(buffer), "%s and %s are typing…",
                      names[0].c_str(), names[1].c_str());
        return buffer;
    }
    char buffer[512];
    if (names.size() == 3) {
        std::snprintf(buffer, sizeof(buffer),
                      "%s, %s and 1 other are typing…", names[0].c_str(),
                      names[1].c_str());
    } else {
        std::snprintf(buffer, sizeof(buffer),
                      "%s, %s and %zu others are typing…", names[0].c_str(),
                      names[1].c_str(), names.size() - 2);
    }
    return buffer;
}

void TypingIndicator::clear() {
    events_.clear();
    has_local_keystroke_ = false;
    local_draft_non_empty_ = false;
    local_last_keystroke_s_ = 0.0;
    typers_.clear();
}

bool TypingIndicator::live_at(const RemoteTyper& typer, double now_s) const {
    if (!std::isfinite(now_s) || now_s < typer.last_report_s) {
        return false;
    }
    return now_s - typer.last_report_s <= config_.remote_timeout_s;
}

TypingIndicator::RemoteTyper* TypingIndicator::find_typer(
    const std::string& agent_id) {
    for (RemoteTyper& typer : typers_) {
        if (typer.agent_id == agent_id) {
            return &typer;
        }
    }
    return nullptr;
}

const TypingIndicator::RemoteTyper* TypingIndicator::find_typer(
    const std::string& agent_id) const {
    for (const RemoteTyper& typer : typers_) {
        if (typer.agent_id == agent_id) {
            return &typer;
        }
    }
    return nullptr;
}

}  // namespace lpoculus
