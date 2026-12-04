// xr_toast.cpp — M8 in-VR toast / notification queue (see
// xr_toast.h).
#include "linkpoint_oculus/xr_toast.h"

#include <cmath>

namespace lpoculus {

const char* toast_kind_name(ToastKind kind) {
    switch (kind) {
        case ToastKind::kInfo:
            return "info";
        case ToastKind::kSuccess:
            return "success";
        case ToastKind::kWarning:
            return "warning";
        case ToastKind::kError:
            return "error";
    }
    return "unknown";
}

bool ToastQueue::is_live(const Toast& toast, double now) {
    // Live while the age is strictly under the lifetime: a
    // toast whose age is exactly its lifetime is gone — the
    // same exclusive boundary as the M4 chat retention prune.
    return now - toast.posted_at_s < toast.lifetime_s;
}

void ToastQueue::prune(double now) {
    std::vector<Toast> live;
    live.reserve(toasts_.size());
    for (const Toast& toast : toasts_) {
        if (is_live(toast, now)) live.push_back(toast);
    }
    toasts_ = std::move(live);
}

std::vector<Toast> ToastQueue::visible() const {
    if (!clock_set_) return toasts_;
    std::vector<Toast> live;
    live.reserve(toasts_.size());
    for (const Toast& toast : toasts_) {
        if (is_live(toast, last_seen_now_)) live.push_back(toast);
    }
    return live;
}

bool ToastQueue::post(ToastKind kind, const std::string& text,
                      double now, double lifetime_s) {
    if (text.empty()) {
        last_error_ = "toast text must not be empty";
        return false;
    }
    if (!std::isfinite(now)) {
        last_error_ = "now must be finite";
        return false;
    }
    if (!std::isfinite(lifetime_s) || lifetime_s <= 0.0) {
        last_error_ = "lifetime must be finite and positive";
        return false;
    }
    if (clock_set_ && now < last_seen_now_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    clock_set_ = true;
    last_seen_now_ = now;
    prune(now);
    // A live toast with the same kind and text is refreshed,
    // not duplicated: its expiry moves, its slot stays.
    for (Toast& toast : toasts_) {
        if (toast.kind == kind && toast.text == text) {
            toast.posted_at_s = now;
            toast.lifetime_s = lifetime_s;
            return true;
        }
    }
    // A new toast at the cap drops the oldest live one.
    if (static_cast<int>(toasts_.size()) >= kMaxVisibleToasts) {
        toasts_.erase(toasts_.begin());
    }
    Toast toast;
    toast.kind = kind;
    toast.text = text;
    toast.posted_at_s = now;
    toast.lifetime_s = lifetime_s;
    toasts_.push_back(std::move(toast));
    return true;
}

bool ToastQueue::tick(double now) {
    if (!std::isfinite(now)) {
        last_error_ = "now must be finite";
        return false;
    }
    if (clock_set_ && now < last_seen_now_) {
        last_error_ = "clock moved backwards";
        return false;
    }
    clock_set_ = true;
    last_seen_now_ = now;
    prune(now);
    return true;
}

void ToastQueue::dismiss_all() { toasts_.clear(); }

}  // namespace lpoculus
