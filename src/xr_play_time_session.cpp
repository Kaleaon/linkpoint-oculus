// xr_play_time_session.cpp — M11 play-time session wiring
// (logic half). The join between the M8.6 SessionClock and
// the M8.6 PlayTimeStore: construction seeds the clock from
// the store, stop_session writes the finished session back
// to the store. Every mutating call refuses on an invalid
// session first, then lets the clock decide — a refused
// call changes nothing (except the documented store-refusal
// branch of stop_session, where the session is already
// stopped and only the persisted file is behind). See the
// header for the contract.
#include "linkpoint_oculus/xr_play_time_session.h"

namespace lpoculus {

PlayTimeSession::PlayTimeSession(PlayTimeStore* store) : store_(store) {
    valid_ = (store_ != nullptr);
    if (valid_) {
        // The store's total is always finite and >= 0 — its
        // own setters and its loader both refuse anything
        // else — so this cannot refuse in practice.
        clock_.set_total_play_s(store_->total_s());
    }
}

bool PlayTimeSession::start_session(double now_s) {
    if (!valid_) {
        last_error_ = "play-time session: invalid (no store)";
        return false;
    }
    if (!clock_.start(now_s)) {
        last_error_ = clock_.last_error();
        return false;
    }
    return true;
}

bool PlayTimeSession::stop_session(double now_s) {
    if (!valid_) {
        last_error_ = "play-time session: invalid (no store)";
        return false;
    }
    if (!clock_.stop(now_s)) {
        last_error_ = clock_.last_error();
        return false;
    }
    // The clock banked the session; write the finished
    // session's elapsed back to the store now, so the total
    // accumulates across runs. The elapsed is finite and
    // >= 0 by the clock's construction, so the store can
    // only refuse this defensively — but if it does, the
    // session is still stopped and the clock's in-memory
    // total still includes it; only the persisted file is
    // behind.
    if (!store_->add_session_s(clock_.last_session_s())) {
        last_error_ = "play-time session: store refused the finished session";
        return false;
    }
    return true;
}

bool PlayTimeSession::reset_for_new_wearer(double now_s) {
    if (!valid_) {
        last_error_ = "play-time session: invalid (no store)";
        return false;
    }
    if (!clock_.reset(now_s)) {
        last_error_ = clock_.last_error();
        return false;
    }
    // The store is deliberately untouched: the persisted
    // total is per-user, and a genuinely different wearer
    // gets a fresh PlayTimeSession on their own store file.
    return true;
}

}  // namespace lpoculus
