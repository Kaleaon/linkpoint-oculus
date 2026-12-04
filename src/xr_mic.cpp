// xr_mic.cpp — M10 push-to-talk / mic mute (see xr_mic.h).

#include "linkpoint_oculus/xr_mic.h"

namespace lpoculus {

const char* mic_mode_name(MicMode mode) {
    switch (mode) {
        case MicMode::kOpen:
            return "open mic";
        case MicMode::kPushToTalk:
            return "push-to-talk";
        default:
            return "";
    }
}

const char* MicState::event_name(MicEventKind kind) {
    switch (kind) {
        case MicEventKind::kMuted:
            return "muted";
        case MicEventKind::kUnmuted:
            return "unmuted";
        case MicEventKind::kTalkStarted:
            return "talk started";
        case MicEventKind::kTalkStopped:
            return "talk stopped";
        case MicEventKind::kModeChanged:
            return "mode changed";
        default:
            return "";
    }
}

bool MicState::is_live() const {
    if (muted_) {
        return false;
    }
    return mode_ == MicMode::kOpen || talk_held_;
}

bool MicState::set_mode(MicMode mode) {
    events_.clear();
    if (mode != MicMode::kOpen && mode != MicMode::kPushToTalk) {
        last_error_ = "invalid mic mode";
        return false;
    }
    if (mode == mode_) {
        return true;
    }
    const bool was_live = is_live();
    mode_ = mode;
    // A hold from the old mode must not leak: switching
    // away from push-to-talk drops it, and switching back
    // must not transmit on a button the wearer is no
    // longer pressing.
    talk_held_ = false;
    events_.push_back(MicEvent{MicEventKind::kModeChanged});
    if (was_live != is_live()) {
        events_.push_back(MicEvent{is_live() ? MicEventKind::kTalkStarted
                                             : MicEventKind::kTalkStopped});
    }
    return true;
}

bool MicState::set_muted(bool muted) {
    events_.clear();
    if (muted == muted_) {
        return true;
    }
    const bool was_live = is_live();
    muted_ = muted;
    events_.push_back(
        MicEvent{muted ? MicEventKind::kMuted : MicEventKind::kUnmuted});
    if (was_live != is_live()) {
        events_.push_back(MicEvent{is_live() ? MicEventKind::kTalkStarted
                                             : MicEventKind::kTalkStopped});
    }
    return true;
}

bool MicState::press_talk() {
    events_.clear();
    if (mode_ == MicMode::kOpen) {
        // The mic is already live in open mode; holding
        // means nothing here and is not recorded.
        return true;
    }
    if (talk_held_) {
        return true;
    }
    const bool was_live = is_live();
    talk_held_ = true;
    if (was_live != is_live()) {
        events_.push_back(MicEvent{MicEventKind::kTalkStarted});
    }
    return true;
}

bool MicState::release_talk() {
    events_.clear();
    if (!talk_held_) {
        return true;
    }
    const bool was_live = is_live();
    talk_held_ = false;
    if (was_live != is_live()) {
        events_.push_back(MicEvent{MicEventKind::kTalkStopped});
    }
    return true;
}

bool MicState::set_talk_held(bool held) {
    return held ? press_talk() : release_talk();
}

std::string MicState::summary_line() const {
    if (muted_) {
        return "Mic: muted";
    }
    if (mode_ == MicMode::kOpen) {
        return "Mic: live (open mic)";
    }
    return talk_held_ ? "Mic: live (push-to-talk)"
                      : "Mic: push-to-talk (not talking)";
}

}  // namespace lpoculus
