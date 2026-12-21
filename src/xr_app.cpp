// xr_app.cpp — M12 the app that owns the wiring (M12.1).
#include "linkpoint_oculus/xr_app.h"

#include <cmath>

namespace lpoculus {

// Two chat lines are the same log line when every field
// the log owns matches (posted_s included) — the same
// comparison the notifier uses for its own watermark, so
// the chat watch skips exactly the lines the drain
// already saw.
bool same_chat_message(const ChatMessage& a, const ChatMessage& b) {
    return a.agent_id == b.agent_id &&
           a.display_name == b.display_name && a.text == b.text &&
           a.from_self == b.from_self && a.posted_s == b.posted_s;
}

bool VrApp::valid_now(double now_s) const {
    if (!std::isfinite(now_s) || now_s < 0.0) {
        last_error_ = "VrApp: invalid time";
        return false;
    }
    if (last_now_s_ >= 0.0 && now_s < last_now_s_) {
        last_error_ = "VrApp: backwards clock";
        return false;
    }
    return true;
}

void VrApp::forward_idle_events() {
    for (const IdleEvent& e : idle_->events()) {
        if (e.kind == IdleEventKind::kWentAway) {
            VrAppEvent forwarded;
            forwarded.kind = VrAppEventKind::kWentAway;
            forwarded.idle_s = e.idle_s;
            events_.push_back(forwarded);
        } else if (e.kind == IdleEventKind::kReturned) {
            VrAppEvent forwarded;
            forwarded.kind = VrAppEventKind::kReturned;
            forwarded.idle_s = e.idle_s;
            events_.push_back(forwarded);
        }
        // kReset is the tracker's own business (start_session
        // notes activity); the app's events carry only the
        // session transitions and the away / returned turns.
    }
}

void VrApp::forward_toast_events() {
    if (notifier_ == nullptr) return;
    for (const ChatToastEvent& e : notifier_->events()) {
        if (e.kind == ChatToastEventKind::kToastPosted) {
            VrAppEvent forwarded;
            forwarded.kind = VrAppEventKind::kToastPosted;
            forwarded.text = e.text;
            events_.push_back(forwarded);
        }
    }
}

void VrApp::note_new_chat_lines() {
    if (summary_ == nullptr || notifier_ == nullptr ||
        notifier_->log() == nullptr)
        return;
    const std::vector<ChatMessage>& messages =
        notifier_->log()->messages();
    // How many leading messages at the last-noted stamp
    // are survivors the watch already counted: a cap drop
    // can only remove the oldest of the noted list, so
    // the survivors are a suffix of it — find the longest
    // prefix of this stamp's group in the log that equals
    // a suffix of the noted list. Everything after that
    // prefix at the same stamp is new. (The notifier's
    // poll does this same walk for its own watermark; the
    // watch keeps its own because the summary counts the
    // self lines the toast drain only skips.)
    std::size_t skip_at_stamp = 0;
    if (summary_chat_last_stamp_ >= 0.0 &&
        !summary_chat_last_stamp_noted_.empty()) {
        std::size_t group_start = messages.size();
        std::size_t group_size = 0;
        for (std::size_t i = 0; i < messages.size(); ++i) {
            if (messages[i].posted_s == summary_chat_last_stamp_) {
                if (group_size == 0) group_start = i;
                ++group_size;
            }
        }
        const std::size_t remembered =
            summary_chat_last_stamp_noted_.size();
        std::size_t best = 0;
        const std::size_t max_try =
            group_size < remembered ? group_size : remembered;
        for (std::size_t k = max_try; k > 0; --k) {
            bool match = true;
            for (std::size_t i = 0; i < k; ++i) {
                if (!same_chat_message(
                        messages[group_start + i],
                        summary_chat_last_stamp_noted_[remembered - k +
                                                      i])) {
                    match = false;
                    break;
                }
            }
            if (match) {
                best = k;
                break;
            }
        }
        skip_at_stamp = best;
    }

    std::size_t skipped_at_stamp = 0;
    for (const ChatMessage& message : messages) {
        if (message.posted_s < summary_chat_last_stamp_) {
            // Already noted: the watermark is the stamp of
            // the most recently noted line, stamps never
            // decrease down the log, so anything older
            // precedes it in arrival order and was noted
            // on an earlier tick.
            continue;
        }
        if (message.posted_s == summary_chat_last_stamp_) {
            if (skipped_at_stamp < skip_at_stamp) {
                ++skipped_at_stamp;
                continue;  // already noted at this stamp
            }
            // A new line at the same stamp: fall through
            // to note it below.
        }
        // A refused note stops the walk at the refused
        // line: the watermark stays behind it, so the next
        // tick retries it, and the frame never fails for
        // it — the way a refused poll keeps its place.
        // Unreachable for a valid app (the constructor
        // rejects a mis-wired summary), so the branch is
        // defensive.
        if (!summary_->note_message(message.from_self)) return;
        // Advance the watermark past the noted line.
        if (message.posted_s == summary_chat_last_stamp_) {
            summary_chat_last_stamp_noted_.push_back(message);
        } else {
            summary_chat_last_stamp_ = message.posted_s;
            summary_chat_last_stamp_noted_.clear();
            summary_chat_last_stamp_noted_.push_back(message);
        }
    }
}

void VrApp::reset_summary_chat_watch() {
    summary_chat_last_stamp_ = -1.0;
    summary_chat_last_stamp_noted_.clear();
    if (notifier_ == nullptr || notifier_->log() == nullptr) return;
    const std::vector<ChatMessage>& messages =
        notifier_->log()->messages();
    if (messages.empty()) return;
    summary_chat_last_stamp_ = messages.back().posted_s;
    for (const ChatMessage& message : messages) {
        if (message.posted_s == summary_chat_last_stamp_)
            summary_chat_last_stamp_noted_.push_back(message);
    }
}

void VrApp::note_gesture_start(GestureKind kind, double at_s) {
    if (summary_ == nullptr) return;
    // A refused note is ignored and the start is not
    // remembered: unreachable for a valid app — the kind
    // was just validated by the player's own start (the
    // call-time half) or is the player's own event (the
    // tick walk) — and a refused note must never fail
    // the call that made the play, the way a refused
    // poll never fails a frame.
    if (!summary_->note_gesture(kind)) return;
    summary_gesture_last_kind_ = kind;
    summary_gesture_last_at_s_ = at_s;
}

void VrApp::note_new_gesture_starts() {
    if (summary_ == nullptr || player_ == nullptr) return;
    // The player's leftover events, read before tick()
    // clears them: a start the app's own play_gesture
    // already noted at call time is still sitting in
    // the buffer, so the remembered (kind, at_s) skips
    // it; a stop or finish for the remembered gesture
    // clears the memory, so a restart of the same kind
    // at the same time counts as a new play. A refused
    // note never fails a frame — the note is simply
    // skipped, and unlike the chat watch there is no
    // retry: the tick below clears the player's events,
    // so a refused start has no buffer left to retry
    // from (unreachable for a valid app: the kind is the
    // player's own event, already validated by its
    // start).
    for (const GestureEvent& e : player_->events()) {
        if (e.kind == GestureEventKind::kStarted) {
            if (e.gesture == summary_gesture_last_kind_ &&
                e.at_s == summary_gesture_last_at_s_) {
                continue;  // already noted at call time
            }
            note_gesture_start(e.gesture, e.at_s);
        } else if (e.gesture == summary_gesture_last_kind_) {
            reset_summary_gesture_watch();
        }
    }
}

void VrApp::reset_summary_gesture_watch() {
    summary_gesture_last_kind_ = GestureKind::kInvalid;
    summary_gesture_last_at_s_ = -1.0;
}

void VrApp::note_new_teleports() {
    TeleportPanel* panel = wired_panels_.teleport;
    if (panel == nullptr) return;
    // Copy before clearing: the drain consumes the
    // buffer whether or not a summary is wired, so a
    // click is never noted twice and never left stale.
    const std::vector<TeleportPanelEvent> events = panel->events();
    panel->clear_events();
    if (summary_ == nullptr) return;
    for (const TeleportPanelEvent& e : events) {
        if (e.kind != TeleportPanelEventKind::kTeleported) continue;
        // A refused note never fails a frame (unreachable
        // for a valid app: note_teleport refuses only on
        // a mis-wired summary, which validity excludes).
        (void)summary_->note_teleport();
    }
}

void VrApp::forward_mic_events() {
    if (mic_ == nullptr) return;
    for (const MicEvent& e : mic_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case MicEventKind::kMuted:
                forwarded.kind = VrAppEventKind::kMicMuted;
                break;
            case MicEventKind::kUnmuted:
                forwarded.kind = VrAppEventKind::kMicUnmuted;
                break;
            case MicEventKind::kTalkStarted:
                forwarded.kind = VrAppEventKind::kMicTalkStarted;
                break;
            case MicEventKind::kTalkStopped:
                forwarded.kind = VrAppEventKind::kMicTalkStopped;
                break;
            case MicEventKind::kModeChanged:
                forwarded.kind = VrAppEventKind::kMicModeChanged;
                break;
        }
        events_.push_back(forwarded);
    }
}

void VrApp::forward_gesture_events() {
    if (player_ == nullptr) return;
    for (const GestureEvent& e : player_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case GestureEventKind::kStarted:
                forwarded.kind = VrAppEventKind::kGestureStarted;
                break;
            case GestureEventKind::kStopped:
                forwarded.kind = VrAppEventKind::kGestureStopped;
                break;
            case GestureEventKind::kFinished:
                forwarded.kind = VrAppEventKind::kGestureFinished;
                break;
        }
        forwarded.gesture = e.gesture;
        forwarded.at_s = e.at_s;
        events_.push_back(forwarded);
    }
}

void VrApp::forward_typing_events() {
    if (typing_ == nullptr) return;
    for (const TypingEvent& e : typing_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case TypingEventKind::kTypingStarted:
                forwarded.kind = VrAppEventKind::kTypingStarted;
                break;
            case TypingEventKind::kTypingStopped:
                forwarded.kind = VrAppEventKind::kTypingStopped;
                break;
            case TypingEventKind::kTypingExpired:
                forwarded.kind = VrAppEventKind::kTypingExpired;
                break;
        }
        forwarded.agent_id = e.agent_id;
        forwarded.at_s = e.at_s;
        events_.push_back(forwarded);
    }
}

void VrApp::forward_nametag_events() {
    if (nametag_store_ == nullptr) return;
    for (const NameTagEvent& e : nametag_store_->options().events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case NameTagEventKind::kSettingChanged:
                forwarded.kind = VrAppEventKind::kNameTagSettingChanged;
                break;
            case NameTagEventKind::kReset:
                forwarded.kind = VrAppEventKind::kNameTagReset;
                break;
        }
        forwarded.setting = e.setting;
        forwarded.value = e.value;
        events_.push_back(forwarded);
    }
}

void VrApp::forward_canned_phrase_events() {
    if (phrases_ == nullptr) return;
    for (const CannedPhraseEvent& e : phrases_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case CannedPhraseEventKind::kPhraseInserted:
                forwarded.kind = VrAppEventKind::kCannedPhraseInserted;
                break;
            case CannedPhraseEventKind::kPhraseSent:
                forwarded.kind = VrAppEventKind::kCannedPhraseSent;
                break;
            case CannedPhraseEventKind::kClosed:
                forwarded.kind = VrAppEventKind::kCannedPhraseClosed;
                break;
        }
        forwarded.text = e.text;
        forwarded.at_s = e.at_s;
        events_.push_back(forwarded);
    }
}

void VrApp::forward_mute_panel_events() {
    if (mute_ == nullptr) return;
    for (const MutePanelEvent& e : mute_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case MutePanelEventKind::kUnmuted:
                forwarded.kind = VrAppEventKind::kMutePanelUnmuted;
                break;
            case MutePanelEventKind::kUnmutedAll:
                forwarded.kind = VrAppEventKind::kMutePanelUnmutedAll;
                break;
            case MutePanelEventKind::kClosed:
                // A close is a click, not an app call — the
                // app never forwards one (unreachable: the
                // app calls only unmute_avatar / unmute_all,
                // which emit no close).
                continue;
        }
        forwarded.agent_id = e.agent_id;
        forwarded.name = e.name;
        forwarded.count = e.count;
        events_.push_back(forwarded);
    }
}

void VrApp::forward_details_events() {
    if (details_ == nullptr) return;
    for (const AvatarDetailsEvent& e : details_->events()) {
        VrAppEvent forwarded;
        switch (e.kind) {
            case AvatarDetailsEventKind::kMuted:
                forwarded.kind = VrAppEventKind::kAvatarMuted;
                break;
            case AvatarDetailsEventKind::kUnmuted:
                forwarded.kind = VrAppEventKind::kAvatarUnmuted;
                break;
            case AvatarDetailsEventKind::kOpened:
            case AvatarDetailsEventKind::kClosed:
                // Open / close are panel clicks, not app
                // toggle calls — never forwarded here
                // (unreachable: toggle_mute emits neither).
                continue;
        }
        forwarded.agent_id = e.agent_id;
        forwarded.name = e.name;
        events_.push_back(forwarded);
    }
}

bool VrApp::register_panels() {
    if (panels_ == nullptr) return true;
    // Register one plain panel: skip it when it is not
    // wired, skip it when it is already registered (a
    // second session, or a caller that registered by
    // hand), refuse anything else — the manager's only
    // other refusals are a null callback, unreachable
    // for a real panel.
    auto reg = [this](PanelId id, auto* panel) -> bool {
        if (panel == nullptr) return true;
        if (panels_->registered(id)) return true;
        if (!panels_->register_panel(id, panel)) {
            last_error_ = panels_->last_error();
            return false;
        }
        return true;
    };
    // Chat goes through the show/hide form, so opening
    // it still marks the log read (see
    // xr_panel_manager.h) — the plain form would
    // silently skip the read-marking the panel promises.
    auto reg_chat = [this]() -> bool {
        if (wired_panels_.chat == nullptr) return true;
        if (panels_->registered(PanelId::kChat)) return true;
        if (!panels_->register_panel_with_show_hide(PanelId::kChat,
                                                    wired_panels_.chat)) {
            last_error_ = panels_->last_error();
            return false;
        }
        return true;
    };
    return reg(PanelId::kSettings, wired_panels_.settings) &&
           reg(PanelId::kTeleport, wired_panels_.teleport) &&
           reg_chat() &&
           reg(PanelId::kFriends, wired_panels_.friends) &&
           reg(PanelId::kHelp, wired_panels_.help) &&
           reg(PanelId::kMute, wired_panels_.mute) &&
           reg(PanelId::kGesturePicker, wired_panels_.gesture_picker) &&
           reg(PanelId::kCannedPhrases, wired_panels_.canned_phrases) &&
           reg(PanelId::kRegion, wired_panels_.region) &&
           reg(PanelId::kNameTag, wired_panels_.name_tags) &&
           reg(PanelId::kChatScope, wired_panels_.chat_scope) &&
           reg(PanelId::kAvatarDetails, wired_panels_.avatar_details) &&
           reg(PanelId::kOnboarding, wired_panels_.onboarding);
}

bool VrApp::startup() {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    // No gate wired: nothing to decide, login proceeds.
    if (gate_ != nullptr && !gate_->startup()) {
        last_error_ = gate_->last_error();
        return false;
    }
    // M15.6: apply the persisted auto-send toggle to the
    // reporter before returning — the app owns the
    // application step main() performs before the crash
    // marker is restored (that restore still precedes any
    // VrApp, so main()'s ordering stands and this is the
    // same value re-applied, not a second decision).
    // With either half unwired there is nothing to apply.
    if (diag_prefs_ != nullptr && diag_reporter_ != nullptr) {
        diag_reporter_->set_enabled(diag_prefs_->auto_send());
    }
    // M16.1: apply the persisted mic state to the wired
    // mic — the same shape as the diagnostics
    // application above. The mode goes first, then the
    // mute: a mode switch clears the hold, and the hold
    // is false at startup anyway, so the order only
    // matters for the mic's own event order. With either
    // half unwired there is nothing to apply. Silent —
    // the mic's own events carry the change, no app
    // event is forwarded here.
    if (mic_store_ != nullptr && mic_ != nullptr) {
        mic_->set_mode(mic_store_->mode());
        mic_->set_muted(mic_store_->muted());
    }
    return true;
}

bool VrApp::start_session(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (play_time_->is_running()) {
        last_error_ = "VrApp: session already running";
        return false;
    }
    // M13.4: the onboarding gate decides first — a start
    // before startup() has run and decided, or while the
    // walkthrough is still showing, refuses with nothing
    // touched: no panels registered, no idle reset, no
    // play-time start. The gate is fail-closed, so a
    // blocked gate is the refusal, not the session.
    if (gate_ != nullptr && !gate_->login_allowed()) {
        last_error_ = "VrApp: onboarding gate not open";
        return false;
    }
    // M13.3: register the wired panels first, so the
    // one-open invariant holds from the first frame. A
    // refusal here leaves the session untouched — the
    // idle tracker and the play-time session have not
    // been touched yet.
    if (!register_panels()) return false;
    // Activity first: a fresh session starts active. The
    // reset is benign if the play-time start then refuses
    // (it only notes activity), and it must run before the
    // play-time start so a refusal here leaves the session
    // untouched.
    if (!idle_->reset(now_s)) {
        last_error_ = idle_->last_error();
        return false;
    }
    // M14.1: resync the wired chat-toast notifier before
    // the session starts, so the toast stream starts
    // fresh at the log's current end — a log that already
    // holds history (a fresh app on a live log, or the
    // previous session's tail) never toasts old chat as if
    // it just arrived, and a missed-messages latch from
    // the last session is cleared instead of surviving
    // into the new one. A refusal here leaves the session
    // untouched; it is unreachable for a valid app — the
    // constructor rejects an invalid wired notifier, and
    // resync refuses only on one — so the branch is
    // defensive.
    if (notifier_ != nullptr && !notifier_->resync()) {
        last_error_ = notifier_->last_error();
        return false;
    }
    if (!play_time_->start_session(now_s)) {
        last_error_ = play_time_->last_error();
        return false;
    }
    // M13.1: a new session starts at 0 — reset the
    // summary counters and clear the stopped block from
    // the last session, so the mirror window never prints
    // the old session's numbers as this one's. The reset
    // runs only after the play-time start succeeded, so a
    // refused start leaves the counters alone.
    if (summary_ != nullptr) (void)summary_->reset();
    // M17.3: the chat watch resets with the counters —
    // the history the log already holds never counts in
    // the new session, the way the start resync above
    // never toasts it.
    reset_summary_chat_watch();
    // M17.4: the gesture watch resets with the counters
    // too — a play in the new session never reads as
    // already noted from the last one.
    reset_summary_gesture_watch();
    // M17.5: the teleport watch's memory is the panel
    // buffer itself — drain it unnoted at the start, so
    // a click from before the session (or the last
    // session's unticked tail) never counts in this one,
    // the way the chat resync above never toasts old
    // history.
    if (wired_panels_.teleport != nullptr)
        wired_panels_.teleport->clear_events();
    stopped_summary_block_.clear();
    stopped_summary_time_s_ = -1.0;
    last_now_s_ = now_s;
    VrAppEvent started;
    started.kind = VrAppEventKind::kSessionStarted;
    events_.push_back(started);
    return true;
}

bool VrApp::stop_session(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // M13.1: snapshot the summary block while the clock
    // is still running, so the time line reads the live
    // elapsed. The snapshot is published only if the stop
    // succeeds — a refused stop discards it, and the
    // counters and the stopped block stay untouched.
    const std::string summary_snapshot =
        summary_ != nullptr ? summary_->block(now_s) : "";
    // M7.4 teardown order: close the open panel, stop the
    // play-time session, stop the resumer, request the
    // M1 diagnostics flush (M12.6). The panel close is
    // not rolled back if the play-time stop then refuses
    // (see the header comment); the resumer stop runs only
    // once the play-time session has stopped; the flush
    // is requested only once the session has fully
    // stopped, and only when the hook is wired — a
    // refused stop requests nothing.
    if (panels_ != nullptr && panels_->current() != PanelId::kNone) {
        (void)panels_->close();
    }
    // M13.6: the keyboard opening ends with the session —
    // disarm the dispatch target and clear the draft, so a
    // stale target never survives logout into the next
    // session. Like the panel close above, this is not
    // rolled back if the play-time stop then refuses: a
    // disarmed target is re-armed by the app, not
    // restored. Neither call can refuse on a valid app
    // (close refuses only an invalid dispatch, which
    // would make the app invalid; clear always succeeds).
    if (dispatch_ != nullptr) (void)dispatch_->close();
    if (keyboard_ != nullptr) keyboard_->clear();
    // M14.6: a gesture playing at logout ends with the
    // session — the avatar leaves the world, so a looping
    // wave must not resume waving in the next session
    // when its tick resumes. Like the panel close above,
    // this is not rolled back if the play-time stop then
    // refuses: a stopped gesture is re-played by the app,
    // not restored. The player's own kStopped carries the
    // stop (the app emits no event for it), and a refusal
    // is unreachable — the clock is validated and the
    // player is only stopped while playing.
    if (player_ != nullptr && player_->is_playing()) {
        (void)player_->stop(now_s);
    }
    // M17.4: the gesture ends with the session, so the
    // watch forgets the noted start — a play in the next
    // session never reads as already noted (the start
    // reset above covers it too; this is the same forget
    // the stop call runs, for the gesture that ended
    // here).
    reset_summary_gesture_watch();
    // M15.1: the typing records end with the session too
    // — the typers left the world with the avatar, and
    // the local draft is gone with the keyboard clear
    // above — so no typer survives into the next session
    // to read as typing on the first frame. Like the
    // gesture stop above, this is not rolled back if the
    // play-time stop then refuses: the records are
    // re-fed by the app, not restored. clear() is silent
    // (the indicator emits no events for it) and always
    // succeeds.
    if (typing_ != nullptr) typing_->clear();
    if (!play_time_->stop_session(now_s)) {
        last_error_ = play_time_->last_error();
        return false;
    }
    if (resumer_ != nullptr) resumer_->stop();
    bool flush_requested = false;
    if (hooks_.request_diagnostics_flush) {
        hooks_.request_diagnostics_flush();
        flush_requested = true;
    }
    // M12.7: the session is over — the cached block is
    // cleared so the mirror window never shows a stale
    // in-session block after logout.
    cached_status_block_.clear();
    cached_status_time_s_ = -1.0;
    // M13.1: publish the snapshot as the post-logout
    // block and reset the counters, so the next session
    // starts at 0. An unwired app publishes an empty
    // block with time -1.
    stopped_summary_block_ = summary_snapshot;
    stopped_summary_time_s_ = summary_ != nullptr ? now_s : -1.0;
    if (summary_ != nullptr) (void)summary_->reset();
    last_now_s_ = now_s;
    VrAppEvent stopped;
    stopped.kind = VrAppEventKind::kSessionStopped;
    events_.push_back(stopped);
    if (flush_requested) {
        VrAppEvent flush;
        flush.kind = VrAppEventKind::kDiagnosticsFlushRequested;
        events_.push_back(flush);
    }
    return true;
}

bool VrApp::tick(double now_s, bool had_input) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (!valid_now(now_s)) return false;
    // M14.2: poll the wired onboarding gate once per
    // tick that passes validation — before the session
    // check, so the frame loop's ticks during onboarding
    // drive the gate open the moment the flow hides, and
    // once per successful tick while a session runs. A
    // refused update never fails a frame: the gate stays
    // as it was and its error stays on the gate, so a
    // blocked gate (startup() never ran) never fails a
    // tick or leaks its error into the app's last_error —
    // the tick's own refusal, when there is one, is still
    // the session check's "no session running" below.
    // The gate's own events carry the open transition
    // (kCompleted / kSkipped); the app emits no event for
    // it.
    if (gate_ != nullptr) (void)gate_->update();
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (had_input) {
        if (!idle_->note_activity(now_s)) {
            last_error_ = idle_->last_error();
            return false;
        }
    } else {
        if (!idle_->update(now_s)) {
            last_error_ = idle_->last_error();
            return false;
        }
    }
    forward_idle_events();
    if (resumer_ != nullptr) (void)resumer_->tick(now_s);
    // M13.5: one drain of the chat log into the toast
    // queue per frame. A poll refusal never fails a
    // frame — the notifier keeps its place at the
    // refused message and retries it on the next frame,
    // and the toasts it did post before the refusal are
    // still forwarded below. M17.2: while the wired chat
    // panel is visible the drain is suppressed — the
    // wearer is already reading the chat, so a toast
    // would duplicate it. The tick marks the new lines
    // seen instead of posting them: the notifier's
    // resync() is that shape (seen without a toast), so
    // a suppressed line never toasts later and the
    // missed latch never fires for it. A resync also
    // clears a latch left from before the panel opened —
    // the wearer is reading the log now, the same way
    // start_session's resync (M14.1) clears a latch from
    // the last session. A toast already posted stays
    // until its M16.4 expiry; only new arrivals are
    // suppressed. With no chat panel wired, or the panel
    // hidden, the poll runs as before.
    if (notifier_ != nullptr) {
        if (wired_panels_.chat != nullptr &&
            wired_panels_.chat->visible()) {
            (void)notifier_->resync();
        } else {
            (void)notifier_->poll(now_s);
        }
    }
    forward_toast_events();
    // M17.3: note the newly-seen log lines into the
    // wired session summary — sent when from_self,
    // received otherwise — so the caller stops calling
    // note_message() by hand. The watch runs after the
    // poll branch and before the log prune below, so a
    // line pruned on this frame was already noted, and it
    // runs on a suppressed tick too: suppression stops
    // the toast, not the count. The watch needs both a
    // summary and a notifier wired; with a summary but
    // no notifier the caller keeps noting by hand. It
    // emits no app event, and a refused note never fails
    // a frame — the watch keeps its place and retries
    // the line on the next tick, the way a refused poll
    // does.
    note_new_chat_lines();
    // M16.4: tick the notifier's toast queue once per
    // frame, so an expired toast leaves the queue on a
    // frame instead of waiting for the frame loop to
    // prune it by hand. A refused queue tick never fails
    // a frame — the queue keeps its toasts and the expiry
    // surfaces when the app clock catches up (reachable
    // only when something drove the queue past the app
    // clock by hand); the queue's own tick is harmless
    // when the frame loop also ticks it — a second tick
    // at the same time drops nothing. The queue's tick
    // emits no events, so there is nothing to forward.
    // The notifier is only valid with a queue wired, so
    // toasts() is non-null here; the check is defensive.
    if (notifier_ != nullptr && notifier_->toasts() != nullptr)
        (void)notifier_->toasts()->tick(now_s);
    // M16.5: prune the notifier's chat log once per
    // frame, so the M4 retention window (300 s) actually
    // runs — today the cap drops the oldest line on post,
    // but nobody calls prune(), so a quiet log keeps stale
    // lines past the window. A refused prune never fails a
    // frame — the log keeps its lines and the prune surfaces
    // when the app clock catches up (reachable only when
    // something posted a message ahead of the app clock by
    // hand); the prune is harmless when the frame loop also
    // prunes it — a second prune at the same time drops
    // nothing. The prune emits no events, so there is
    // nothing to forward: a pruned line simply stops being
    // history, and the read watermark slides with it, so
    // the unread count stays honest. The notifier is only
    // valid with a log wired, so log() is non-null here;
    // the check is defensive. The poll ran first, so a line
    // pruned on this frame was already drained — the
    // missed-messages latch only fires for a line the
    // notifier never saw, the way a cap drop does.
    if (notifier_ != nullptr && notifier_->log() != nullptr)
        (void)notifier_->log()->prune(now_s);
    // M16.6: prune the wired M4 roster once per frame,
    // so a stale avatar leaves the roster — and the
    // radar, the friends panel, the voice meter, and the
    // name tags that read it — on a frame instead of
    // waiting for the frame loop to remember it by hand.
    // A refused prune never fails a frame — the roster
    // keeps its records and the prune surfaces when the
    // app clock catches up; the only refusal is a bad
    // config, which the constructor already rejects, so
    // the branch is defensive, and a roster driven past
    // the app clock by hand simply reads as not stale
    // (a negative age never exceeds stale_after_s). The
    // prune is harmless when the frame loop also prunes
    // it — a second prune at the same time drops
    // nothing. The prune's own events (kSpeakingStopped
    // + kAvatarLeft per dropped avatar) stay on the
    // roster: the app forwards nothing — it owns no
    // avatar-arrival / left event kind — and the leg
    // reads roster->events() after tick(), the way it
    // reads the gate's events, before the next tick's
    // prune clears them. The prune clears the roster's
    // events first (the roster's own contract), so a
    // presence feed the frame loop drove between ticks
    // is replaced by this frame's prune events.
    if (roster_ != nullptr) (void)roster_->prune_stale(now_s);
    // M17.1: refresh the wired M8.2 nearby radar once per
    // frame, with the wired rig's head pose, so the radar's
    // contact list is the frame's own instead of waiting
    // for the frame loop to refresh it by hand. The prune
    // ran first, so a stale avatar the prune just dropped
    // is already gone from the list on this frame. A
    // refused refresh never fails a frame — the radar
    // keeps its last contact list and the refresh
    // surfaces on the next frame; a rig head pose can only
    // refuse on a null out, which the app never passes,
    // and a radar refresh on the rig's yaw-only head pose
    // never hits the looking-straight-up refusal, so the
    // branch is defensive. The refresh emits no events,
    // so there is nothing to forward. The refresh is
    // harmless when the frame loop also refreshes the
    // radar — a second refresh at the same head pose
    // rebuilds the same list. With no rig or no radar
    // wired nothing refreshes.
    if (rig_ != nullptr && radar_ != nullptr) {
        double head_position[3];
        double head_orientation[4];
        if (rig_->head_pose(head_position, head_orientation))
            (void)radar_->refresh(head_position, head_orientation);
    }
    // M17.4: note the gesture starts the player made
    // since the last tick into the wired session summary
    // — the starts a picker-panel click drove directly,
    // which play_gesture() never saw. The walk reads the
    // player's leftover events BEFORE the tick below
    // clears them: a panel-driven start never reaches
    // the app's forwarded events (the forward runs after
    // the tick, so the panel-click case's events read
    // exactly {finished}), and the queue text's "from the
    // player events it already forwards" would miss every
    // panel-driven play. Starts the app's own
    // play_gesture() already noted at call time are
    // skipped by the remembered (kind, at_s). The watch
    // emits no app event, and a refused note never fails
    // a frame.
    note_new_gesture_starts();
    // M17.5: drain the wired teleport panel's events
    // into the session summary — a genuine teleport
    // notes once, history navigation and Close are
    // drained unnoted. The panel has no per-frame clear
    // of its own, so the watch consumes the buffer
    // (clear_events); a refused tick never reaches here,
    // so the click stays buffered and the next good tick
    // counts it. The watch emits no app event, and a
    // refused note never fails a frame.
    note_new_teleports();
    // M14.6: advance the wired gesture player once per
    // frame, so a one-shot gesture finishes on a frame
    // and the finish is forwarded as the app's own event.
    // A refused player tick never fails a frame — the
    // player keeps its place at the refused time and the
    // finish surfaces when the app clock catches up
    // (reachable only when the picker panel drove the
    // player past the app clock by hand); the player's own
    // tick is harmless when the panel also ticks it — a
    // second tick at the same time is a no-op.
    if (player_ != nullptr) (void)player_->tick(now_s);
    forward_gesture_events();
    // M15.1: prune the wired typing indicator once per
    // frame, so a remote typer who stopped typing expires
    // on a frame and the expiry is forwarded as the app's
    // own kTypingExpired event, at the exact expiry time
    // (last report + remote_timeout_s) rather than the
    // tick's time. A refused prune never fails a frame —
    // the indicator keeps its records and the expiry
    // surfaces when the app clock catches up (reachable
    // only when something drove the indicator past the
    // app clock by hand); the prune is harmless when the
    // frame loop also prunes it — a second prune at the
    // same time drops nothing.
    if (typing_ != nullptr) (void)typing_->prune(now_s);
    forward_typing_events();
    // M12.7: refresh the cached block once per
    // successful tick, after the idle tracker and the
    // resumer have advanced, so the block the mirror
    // window paints is the frame's own.
    refresh_status_block(now_s);
    last_now_s_ = now_s;
    return true;
}

void VrApp::refresh_status_block(double now_s) {
    if (status_ == nullptr) return;
    const std::string fresh = status_->block(now_s);
    if (!fresh.empty()) {
        cached_status_block_ = fresh;
        cached_status_time_s_ = now_s;
    }
    // A refusal keeps the last good block (and its
    // time): the mirror shows the previous frame's block
    // rather than going blank. Unreachable after tick's
    // own clock validation — block() only refuses a bad
    // clock — but the cache must never depend on it.
}

std::string VrApp::status_block(double now_s) const {
    if (status_ == nullptr) return "";
    std::string block = status_->block(now_s);
    if (block.empty()) last_error_ = status_->last_error();
    return block;
}

bool VrApp::note_message(bool from_self) {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (summary_ == nullptr) {
        last_error_ = "VrApp: no session summary wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!summary_->note_message(from_self)) {
        last_error_ = summary_->last_error();
        return false;
    }
    return true;
}

bool VrApp::note_gesture(GestureKind kind) {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (summary_ == nullptr) {
        last_error_ = "VrApp: no session summary wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!summary_->note_gesture(kind)) {
        last_error_ = summary_->last_error();
        return false;
    }
    return true;
}

bool VrApp::note_teleport() {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (summary_ == nullptr) {
        last_error_ = "VrApp: no session summary wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!summary_->note_teleport()) {
        last_error_ = summary_->last_error();
        return false;
    }
    return true;
}

bool VrApp::open_avatar_details(const FriendsPanelEvent& event) {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (details_ == nullptr) {
        last_error_ = "VrApp: no avatar details panel wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (event.kind != FriendsPanelEventKind::kFaced) {
        last_error_ = "VrApp: only a faced event opens the details panel";
        return false;
    }
    // With a manager wired, the details panel must
    // already be registered with it before anything
    // opens: otherwise the manager would not know the
    // panel is open and the one-open invariant would
    // break. Registration is M13.3's job; until then
    // the app refuses rather than opening outside the
    // manager.
    if (panels_ != nullptr &&
        !panels_->registered(PanelId::kAvatarDetails)) {
        last_error_ =
            "VrApp: avatar details not registered with the panel manager";
        return false;
    }
    // Open the details panel first, so the subject is
    // set: a refusal (the avatar left the roster since
    // the click) leaves the friends panel open and the
    // manager untouched.
    if (!details_->open_from_friends_event(event)) {
        last_error_ = details_->last_error();
        return false;
    }
    // Then open through the manager, so the friends
    // panel closes and the details panel is recorded as
    // the open one. The registered check above makes a
    // refusal unreachable here — open's only refusals
    // are kNone and unregistered — but if it ever did
    // refuse, the details panel is closed again so the
    // call leaves everything as it was.
    if (panels_ != nullptr &&
        !panels_->open(PanelId::kAvatarDetails)) {
        last_error_ = panels_->last_error();
        (void)details_->close();
        return false;
    }
    return true;
}

bool VrApp::open_keyboard_for_chat(const ChatPanelEvent& event) {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (keyboard_ == nullptr) {
        last_error_ = "VrApp: no keyboard wired";
        return false;
    }
    if (dispatch_ == nullptr) {
        last_error_ = "VrApp: no keyboard dispatch wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (event.kind != ChatPanelEventKind::kTypeRequested) {
        last_error_ =
            "VrApp: only a type-requested event opens the keyboard "
            "for chat";
        return false;
    }
    // Arm first, then clear the draft: a refused arm
    // leaves the draft untouched, and the clear cannot
    // fail — so a successful open always leaves a fresh
    // draft behind an armed chat target, never a stale
    // one behind a refused one.
    if (!dispatch_->open_for_chat()) {
        last_error_ = dispatch_->last_error();
        return false;
    }
    keyboard_->clear();
    return true;
}

bool VrApp::open_keyboard_for_search(const ChatPanelEvent& event) {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (keyboard_ == nullptr) {
        last_error_ = "VrApp: no keyboard wired";
        return false;
    }
    if (dispatch_ == nullptr) {
        last_error_ = "VrApp: no keyboard dispatch wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (event.kind != ChatPanelEventKind::kSearchRequested) {
        last_error_ =
            "VrApp: only a search-requested event opens the keyboard "
            "for search";
        return false;
    }
    // Arm first, then clear — the same fresh-draft rule
    // as the chat opening.
    if (!dispatch_->open_for_search()) {
        last_error_ = dispatch_->last_error();
        return false;
    }
    keyboard_->clear();
    return true;
}

bool VrApp::close_keyboard() {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (keyboard_ == nullptr && dispatch_ == nullptr) {
        last_error_ = "VrApp: no keyboard or dispatch wired";
        return false;
    }
    // Disarm without routing (a no-op success when
    // nothing is armed), then clear the draft: a
    // half-typed draft never survives a dismiss either.
    // Neither call can refuse on a valid app (close
    // refuses only an invalid dispatch; clear always
    // succeeds).
    if (dispatch_ != nullptr) (void)dispatch_->close();
    if (keyboard_ != nullptr) keyboard_->clear();
    return true;
}

bool VrApp::clear_chat_search() {
    if (!valid_) {
        last_error_ =
            "VrApp: invalid app (null play-time or idle, or mis-wired "
            "summary)";
        return false;
    }
    if (wired_panels_.chat == nullptr) {
        last_error_ = "VrApp: no chat panel wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // Clear the filter first: a refused clear leaves the
    // keyboard opening alone, so a failed clear never
    // dismisses a keyboard the wearer is still typing in.
    if (!wired_panels_.chat->clear_search()) {
        last_error_ = wired_panels_.chat->last_error();
        return false;
    }
    // When the keyboard is open for a search, the clear
    // closes the opening too — the query is gone, so the
    // draft behind it is done. A chat draft is left
    // alone: it is still being typed, and the filter has
    // nothing to do with it.
    if (keyboard_target() == KeyboardSubmitTarget::kSearch &&
        !close_keyboard()) {
        return false;
    }
    return true;
}

bool VrApp::set_mic_muted(bool muted) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mic_ == nullptr) {
        last_error_ = "VrApp: no mic wired";
        return false;
    }
    if (!mic_->set_muted(muted)) {
        last_error_ = mic_->last_error();
        return false;
    }
    // M16.1: write the new mute through to the store, so
    // the choice survives a relaunch. A no-op set (the
    // mute already held) still saves — the write is
    // idempotent, the same value. With no store wired
    // there is nothing to persist.
    if (mic_store_ != nullptr) mic_store_->set_muted(muted);
    forward_mic_events();
    return true;
}

bool VrApp::toggle_mic_muted() {
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mic_ == nullptr) {
        last_error_ = "VrApp: no mic wired";
        return false;
    }
    // Read the live mute first, so the set flips exactly
    // what the mic holds now — never a stale value.
    return set_mic_muted(!mic_->is_muted());
}

bool VrApp::set_mic_mode(MicMode mode) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mic_ == nullptr) {
        last_error_ = "VrApp: no mic wired";
        return false;
    }
    if (!mic_->set_mode(mode)) {
        last_error_ = mic_->last_error();
        return false;
    }
    // M16.1: write the new mode through to the store, so
    // the choice survives a relaunch — the same shape as
    // the mute above. With no store wired there is
    // nothing to persist.
    if (mic_store_ != nullptr) mic_store_->set_mode(mode);
    forward_mic_events();
    return true;
}

bool VrApp::set_mic_talk_held(bool held) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mic_ == nullptr) {
        last_error_ = "VrApp: no mic wired";
        return false;
    }
    if (!mic_->set_talk_held(held)) {
        last_error_ = mic_->last_error();
        return false;
    }
    // M16.1: the hold is never persisted — it is a live
    // button, not a choice — so no store call here, the
    // way there is one in set_mic_muted / set_mic_mode.
    forward_mic_events();
    return true;
}

bool VrApp::set_chat_scope(ChatScope scope) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (scope_ == nullptr) {
        last_error_ = "VrApp: no chat scope wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // The scope change may move the whisper target too
    // (Whisper keeps a listed stored target, otherwise
    // picks the nearest avatar; Nearby / Shout clears
    // it), so the before / after comparison — not the
    // call's return — decides whether anything changed.
    // The selector's set_* paths emit no events of their
    // own, so the app emits the change itself.
    const ChatScope before_scope = scope_->scope();
    const std::string before_id = scope_->whisper_target_id();
    const std::string before_name = scope_->whisper_target_name();
    if (!scope_->set_scope(scope)) {
        last_error_ = scope_->last_error();
        return false;
    }
    if (scope_->scope() == before_scope &&
        scope_->whisper_target_id() == before_id &&
        scope_->whisper_target_name() == before_name) {
        return true;
    }
    VrAppEvent changed;
    changed.kind = VrAppEventKind::kChatScopeChanged;
    changed.scope = scope_->scope();
    changed.agent_id = scope_->whisper_target_id();
    changed.name = scope_->whisper_target_name();
    events_.push_back(changed);
    return true;
}

bool VrApp::set_chat_whisper_target(const std::string& agent_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (scope_ == nullptr) {
        last_error_ = "VrApp: no chat scope wired";
        return false;
    }
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // Picking a target also flips the scope to Whisper,
    // so the comparison covers the scope as well as the
    // id — the name follows the id and cannot change on
    // its own. One event, like the selector's target-row
    // click, which emits only kTargetChanged.
    const ChatScope before_scope = scope_->scope();
    const std::string before_id = scope_->whisper_target_id();
    if (!scope_->set_whisper_target(agent_id)) {
        last_error_ = scope_->last_error();
        return false;
    }
    if (scope_->scope() == before_scope &&
        scope_->whisper_target_id() == before_id) {
        return true;
    }
    VrAppEvent changed;
    changed.kind = VrAppEventKind::kChatScopeTargetChanged;
    changed.scope = scope_->scope();
    changed.agent_id = scope_->whisper_target_id();
    changed.name = scope_->whisper_target_name();
    events_.push_back(changed);
    return true;
}

bool VrApp::play_gesture(GestureKind kind, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (player_ == nullptr) {
        last_error_ = "VrApp: no gesture player wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!player_->start(kind, now_s)) {
        last_error_ = player_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    forward_gesture_events();
    // M17.4: the watch notes the play now, at call time,
    // so the play counts even if the session stops before
    // the next tick — and so a second play before the
    // next tick is not lost when it clears the player's
    // events. The tick walk skips this start by the
    // remembered (kind, at_s). No summary wired means no
    // note, and the play still succeeds.
    note_gesture_start(kind, now_s);
    return true;
}

bool VrApp::stop_gesture(double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (player_ == nullptr) {
        last_error_ = "VrApp: no gesture player wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!player_->stop(now_s)) {
        last_error_ = player_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    forward_gesture_events();
    // M17.4: the stop ends the noted gesture — forget it
    // now, not on the next tick's walk, so a restart of
    // the same kind at the same time before any tick
    // still counts as a new play (the restart overwrites
    // the stop in the player's events buffer, so the
    // walk would never see the stop).
    reset_summary_gesture_watch();
    return true;
}

bool VrApp::note_local_keystroke(double now_s) {
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (typing_ == nullptr) {
        last_error_ = "VrApp: no typing indicator wired";
        return false;
    }
    if (keyboard_ == nullptr) {
        last_error_ = "VrApp: no keyboard wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // The indicator reads the keyboard's draft itself:
    // a non-empty draft counts as typing while the last
    // keystroke is recent, an empty draft clears typing
    // at once. Local typing changes emit no events, so
    // this forwards nothing — a note_* call, like
    // note_message: it never clears events() and never
    // moves them.
    if (!typing_->note_local_keystroke(*keyboard_, now_s)) {
        last_error_ = typing_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    return true;
}

bool VrApp::set_remote_typing(const std::string& agent_id,
                              const std::string& display_name,
                              double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (typing_ == nullptr) {
        last_error_ = "VrApp: no typing indicator wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    if (!typing_->set_remote_typing(agent_id, display_name, now_s)) {
        last_error_ = typing_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    forward_typing_events();
    return true;
}

bool VrApp::clear_remote_typing(const std::string& agent_id,
                                double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (typing_ == nullptr) {
        last_error_ = "VrApp: no typing indicator wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // Clearing an id that is not typing is a normal
    // state, not an error — the indicator says so
    // itself — so the app answers it as a no-op success
    // with no event, the way a repeated mic mute is a
    // success with no event. The check reads liveness at
    // now_s, so a record past its timeout but not yet
    // pruned counts as not typing here, and the next
    // tick's prune carries its expiry.
    if (!typing_->is_typing(agent_id, now_s)) {
        last_now_s_ = now_s;
        return true;
    }
    if (!typing_->clear_remote_typing(agent_id, now_s)) {
        last_error_ = typing_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    forward_typing_events();
    return true;
}

bool VrApp::set_nametag_show_tags(bool show) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (nametag_store_ == nullptr) {
        last_error_ = "VrApp: no name-tag store wired";
        return false;
    }
    if (!nametag_store_->set_show_tags(show)) {
        last_error_ = nametag_store_->options().last_error();
        return false;
    }
    forward_nametag_events();
    return true;
}

bool VrApp::set_nametag_max_distance_m(double distance_m) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (nametag_store_ == nullptr) {
        last_error_ = "VrApp: no name-tag store wired";
        return false;
    }
    if (!nametag_store_->set_max_distance_m(distance_m)) {
        last_error_ = nametag_store_->options().last_error();
        return false;
    }
    forward_nametag_events();
    return true;
}

bool VrApp::set_nametag_speaking_highlight(bool highlight) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (nametag_store_ == nullptr) {
        last_error_ = "VrApp: no name-tag store wired";
        return false;
    }
    if (!nametag_store_->set_speaking_highlight(highlight)) {
        last_error_ = nametag_store_->options().last_error();
        return false;
    }
    forward_nametag_events();
    return true;
}

bool VrApp::reset_nametag_options() {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (nametag_store_ == nullptr) {
        last_error_ = "VrApp: no name-tag store wired";
        return false;
    }
    nametag_store_->reset();
    forward_nametag_events();
    return true;
}

bool VrApp::use_canned_phrase(int row, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (phrases_ == nullptr) {
        last_error_ = "VrApp: no canned phrases panel wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    if (!play_time_->is_running()) {
        last_error_ = "VrApp: no session running";
        return false;
    }
    // Phrase rows only: the Close row is not a phrase,
    // and a row outside the table is a caller bug, not a
    // click — the panel closes through the manager. The
    // row kind is the panel's own contract, so the app
    // never reimplements the row geometry: fixed rows
    // 0..7, then the custom rows in store order.
    if (phrases_->row_kind(row) != CannedPhraseRowKind::kPhrase) {
        last_error_ = "VrApp: invalid canned phrase row";
        return false;
    }
    // The row's centre, top to bottom: row 0 spans v
    // (1 - 1/count, 1], the last phrase row spans v [0,
    // 1/count). The centre sits half a row from every
    // boundary, so the panel's row_at convention lands on
    // this row whatever the binary rounding — the app never
    // reimplements the row geometry, it clicks the row's
    // middle.
    const double v = 1.0 - (static_cast<double>(row) + 0.5) /
                               static_cast<double>(phrases_->row_count());
    if (!phrases_->handle_click(0.5, v, now_s)) {
        last_error_ = phrases_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    forward_canned_phrase_events();
    return true;
}

bool VrApp::set_canned_phrase_target(PhraseTarget target) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (phrases_ == nullptr) {
        last_error_ = "VrApp: no canned phrases panel wired";
        return false;
    }
    // A switch to the target already held is a no-op
    // success with no event, the way a scope set that
    // changes nothing is — the panel itself reports
    // nothing on a switch, so the app is the only voice
    // for it, and it stays quiet when nothing changed.
    if (phrases_->target() == target) return true;
    if (!phrases_->set_target(target)) {
        last_error_ = phrases_->last_error();
        return false;
    }
    VrAppEvent changed;
    changed.kind = VrAppEventKind::kCannedPhraseTargetChanged;
    changed.target = phrases_->target();
    events_.push_back(changed);
    return true;
}

bool VrApp::add_custom_phrase(const std::string& text) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (phrases_ == nullptr) {
        last_error_ = "VrApp: no canned phrases panel wired";
        return false;
    }
    if (!phrases_->add_custom_phrase(text)) {
        last_error_ = phrases_->last_error();
        return false;
    }
    // The panel's add emits nothing itself, so the app
    // emits the change — the phrase and the new phrase's
    // custom index (the last row of the custom list).
    VrAppEvent added;
    added.kind = VrAppEventKind::kCustomPhraseAdded;
    added.text = text;
    added.count = static_cast<std::size_t>(phrases_->custom_phrase_count() - 1);
    events_.push_back(added);
    return true;
}

bool VrApp::rename_custom_phrase(int index, const std::string& text) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (phrases_ == nullptr) {
        last_error_ = "VrApp: no canned phrases panel wired";
        return false;
    }
    // A rename to the text already held is a no-op success
    // with no event, the way a scope set that changes
    // nothing is — the panel reports the no-op through the
    // store, so check it before the call. The index must
    // be in range first: phrase_at() returns "" for a bad
    // index, and an empty new text must refuse, not no-op.
    if (phrases_->custom_store() != nullptr && index >= 0 &&
        index < phrases_->custom_phrase_count() &&
        phrases_->custom_store()->phrase_at(index) == text) {
        return true;
    }
    if (!phrases_->rename_custom_phrase(index, text)) {
        last_error_ = phrases_->last_error();
        return false;
    }
    VrAppEvent renamed;
    renamed.kind = VrAppEventKind::kCustomPhraseRenamed;
    renamed.text = text;
    renamed.count = static_cast<std::size_t>(index);
    events_.push_back(renamed);
    return true;
}

bool VrApp::remove_custom_phrase(int index) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (phrases_ == nullptr) {
        last_error_ = "VrApp: no canned phrases panel wired";
        return false;
    }
    // The removed phrase is gone after the call, so read
    // it first — the event carries what left the list.
    const std::string removed =
        phrases_->phrase_at_row(canned_phrase_count() + index);
    if (!phrases_->remove_custom_phrase(index)) {
        last_error_ = phrases_->last_error();
        return false;
    }
    VrAppEvent removed_event;
    removed_event.kind = VrAppEventKind::kCustomPhraseRemoved;
    removed_event.text = removed;
    removed_event.count = static_cast<std::size_t>(index);
    events_.push_back(removed_event);
    return true;
}

bool VrApp::unmute_avatar(const std::string& agent_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mute_ == nullptr) {
        last_error_ = "VrApp: no mute panel wired";
        return false;
    }
    // No session required: the mute set is local state
    // that survives a drop and a reconnect, so the
    // mirror window unmutes before login and after
    // logout alike — and no clock: the panel keeps no
    // time, so this never moves the app's clock floor.
    if (!mute_->unmute_avatar(agent_id)) {
        last_error_ = mute_->last_error();
        return false;
    }
    forward_mute_panel_events();
    return true;
}

bool VrApp::unmute_all() {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (mute_ == nullptr) {
        last_error_ = "VrApp: no mute panel wired";
        return false;
    }
    // No session required and no clock, like
    // unmute_avatar — the mute set is process state, not
    // session state, and a stop never touches it.
    if (!mute_->unmute_all()) {
        last_error_ = mute_->last_error();
        return false;
    }
    forward_mute_panel_events();
    return true;
}

bool VrApp::toggle_mute() {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (details_ == nullptr) {
        last_error_ = "VrApp: no avatar details panel wired";
        return false;
    }
    // No session required and no clock, like
    // unmute_avatar — the mute set is local state that
    // survives a drop, a reconnect, and logout.
    if (!details_->toggle_mute()) {
        last_error_ = details_->last_error();
        return false;
    }
    forward_details_events();
    return true;
}

bool VrApp::mute_avatar(const std::string& agent_id) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (details_ == nullptr) {
        last_error_ = "VrApp: no avatar details panel wired";
        return false;
    }
    if (agent_id.empty() || agent_id != details_->subject_id()) {
        last_error_ = "VrApp: avatar is not the details subject";
        return false;
    }
    if (details_->roster() != nullptr &&
        details_->roster()->is_muted(agent_id)) {
        last_error_ = "VrApp: avatar is already muted";
        return false;
    }
    if (!details_->toggle_mute()) {
        last_error_ = details_->last_error();
        return false;
    }
    forward_details_events();
    return true;
}

bool VrApp::feed_local_voice_level(double level, double now_s) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (meter_ == nullptr) {
        last_error_ = "VrApp: no voice level meter wired";
        return false;
    }
    if (!valid_now(now_s)) return false;
    // No session required: the mic is process state, not
    // session state — the frame loop feeds from launch —
    // but a clock call all the same, since the meter keeps
    // time (its local timeout, its backwards-clock floor).
    if (!meter_->set_local_level(level, now_s)) {
        last_error_ = meter_->last_error();
        return false;
    }
    last_now_s_ = now_s;
    // The meter emits no events, so nothing forwards here.
    return true;
}

bool VrApp::set_diagnostics_auto_send(bool enabled) {
    events_.clear();
    if (!valid_) {
        last_error_ = "VrApp: invalid app (null play-time or idle, or mis-wired summary)";
        return false;
    }
    if (diag_prefs_ == nullptr) {
        last_error_ = "VrApp: no diagnostics prefs wired";
        return false;
    }
    // No session required: the toggle is process state,
    // not session state — and no clock: neither half
    // keeps time, so this never moves the app's clock
    // floor. One call moves both halves: the persisted
    // choice first (write-through, so a crash right
    // after the click still leaves the choice on disk),
    // then the live reporter flag, so the reporter and
    // the checkbox agree in the same call. With no
    // reporter wired the choice still persists and the
    // leg applies it at the next launch. Neither setter
    // refuses — the prefs' write failure keeps the
    // in-memory state — so there is no refusal path
    // past the prefs check, and neither half emits
    // events, so nothing forwards here.
    diag_prefs_->set_auto_send(enabled);
    if (diag_reporter_ != nullptr) {
        diag_reporter_->set_enabled(enabled);
    }
    return true;
}

bool VrApp::nametag_tag_state_for(const SocialRoster& roster,
                                  const std::string& agent_id,
                                  const double head_position[3],
                                  const double head_orientation[4],
                                  NameTagState* out) const {
    if (nametag_store_ == nullptr) {
        last_error_ = "VrApp: no name-tag store wired";
        return false;
    }
    if (!nametag_store_->options().tag_state_for(
            roster, agent_id, head_position, head_orientation, out)) {
        last_error_ = nametag_store_->options().last_error();
        return false;
    }
    return true;
}

std::string VrApp::summary_block(double now_s) const {
    if (summary_ == nullptr) return "";
    std::string block = summary_->block(now_s);
    if (block.empty()) last_error_ = summary_->last_error();
    return block;
}

const char* VrApp::event_name(VrAppEventKind kind) {
    switch (kind) {
        case VrAppEventKind::kSessionStarted: return "session-started";
        case VrAppEventKind::kSessionStopped: return "session-stopped";
        case VrAppEventKind::kWentAway: return "went-away";
        case VrAppEventKind::kReturned: return "returned";
        case VrAppEventKind::kDiagnosticsFlushRequested:
            return "diagnostics-flush-requested";
        case VrAppEventKind::kToastPosted: return "toast-posted";
        case VrAppEventKind::kMicMuted: return "mic-muted";
        case VrAppEventKind::kMicUnmuted: return "mic-unmuted";
        case VrAppEventKind::kMicTalkStarted: return "mic-talk-started";
        case VrAppEventKind::kMicTalkStopped: return "mic-talk-stopped";
        case VrAppEventKind::kMicModeChanged: return "mic-mode-changed";
        case VrAppEventKind::kChatScopeChanged: return "chat-scope-changed";
        case VrAppEventKind::kChatScopeTargetChanged:
            return "chat-scope-target-changed";
        case VrAppEventKind::kGestureStarted: return "gesture-started";
        case VrAppEventKind::kGestureStopped: return "gesture-stopped";
        case VrAppEventKind::kGestureFinished: return "gesture-finished";
        case VrAppEventKind::kTypingStarted: return "typing-started";
        case VrAppEventKind::kTypingStopped: return "typing-stopped";
        case VrAppEventKind::kTypingExpired: return "typing-expired";
        case VrAppEventKind::kNameTagSettingChanged:
            return "nametag-setting-changed";
        case VrAppEventKind::kNameTagReset: return "nametag-reset";
        case VrAppEventKind::kCannedPhraseInserted:
            return "canned-phrase-inserted";
        case VrAppEventKind::kCannedPhraseSent:
            return "canned-phrase-sent";
        case VrAppEventKind::kCannedPhraseClosed:
            return "canned-phrase-closed";
        case VrAppEventKind::kCannedPhraseTargetChanged:
            return "canned-phrase-target-changed";
        case VrAppEventKind::kMutePanelUnmuted:
            return "mute-panel-unmuted";
        case VrAppEventKind::kMutePanelUnmutedAll:
            return "mute-panel-unmuted-all";
        case VrAppEventKind::kCustomPhraseAdded:
            return "custom-phrase-added";
        case VrAppEventKind::kCustomPhraseRenamed:
            return "custom-phrase-renamed";
        case VrAppEventKind::kCustomPhraseRemoved:
            return "custom-phrase-removed";
        case VrAppEventKind::kAvatarMuted: return "avatar-muted";
        case VrAppEventKind::kAvatarUnmuted: return "avatar-unmuted";
    }
    return "unknown";
}

}  // namespace lpoculus
