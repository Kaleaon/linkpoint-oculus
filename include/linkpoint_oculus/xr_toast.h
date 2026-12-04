// xr_toast.h — M8 in-VR toast / notification queue.
//
// The M8.1 logic half: transient system messages in the headset,
// so the wearer is told what just happened without opening a
// panel — login succeeded / failed, teleport done, a friend
// arrived, the session is reconnecting, a chat message arrived
// while the log was closed. A toast is a short text with a kind
// (info / success / warning / error) and a lifetime; the queue
// holds at most kMaxVisibleToasts live toasts, oldest first, and
// the Filament leg draws them stacked somewhere the wearer can
// see them without turning (where exactly is Joe's call when
// work reaches it).
//
// Rules, in the same spirit as the M4 chat log:
//   * post() refuses an empty text, a non-finite `now` or
//     lifetime, a lifetime <= 0, or a `now` behind the queue's
//     clock (backwards clock refused, like the chat retention
//     prune and the idle tracker) — a refused post leaves the
//     queue alone and sets last_error.
//   * Posting a toast whose kind and text match a LIVE toast
//     does not add a second copy: it refreshes the live
//     one's posted time (and lifetime, when the new call
//     passes one), so a repeated "Reconnecting..." does not
//     stack four copies. The refreshed toast keeps its slot
//     in oldest-first order — only its expiry moves.
//   * A new toast at the cap drops the oldest live toast.
//     A refresh never drops anything.
//   * tick(now) prunes expired toasts. A toast is live while
//     now - posted_at < lifetime: the expiry boundary is
//     EXCLUSIVE, like the chat retention prune — a toast whose
//     age is exactly its lifetime is gone. tick() refuses a
//     backwards clock the same way post() does.
//   * visible() returns the live toasts, oldest first,
//     filtered against the queue's clock; count() is its
//     size. dismiss_all() clears the queue.
// Nothing here calls OpenXR, nothing renders, and nothing
// talks to the grid: the queue is a sink for events the app
// already has (the login controller, the resumer, the roster,
// the chat log). All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run proves it
// against a real headset. The Filament leg that draws the
// toasts and decides where they float is Windows-gated.
#pragma once

#include <string>
#include <vector>

namespace lpoculus {

// --- Toast kinds --------------------------------------------------------
// "info", "success", "warning", "error"; "unknown" for anything else.
enum class ToastKind : int {
    kInfo = 0,
    kSuccess = 1,
    kWarning = 2,
    kError = 3,
};

const char* toast_kind_name(ToastKind kind);

// --- Limits -------------------------------------------------------------
// At most four toasts on screen at once — a headset stack wider
// than that stops being a glance and starts being a panel.
inline constexpr int kMaxVisibleToasts = 4;
// A toast lives 5 s unless the caller passes a lifetime.
inline constexpr double kDefaultToastLifetimeS = 5.0;

// --- One toast ----------------------------------------------------------
struct Toast {
    ToastKind kind = ToastKind::kInfo;
    std::string text;
    double posted_at_s = 0.0;
    double lifetime_s = kDefaultToastLifetimeS;
};

// --- Toast queue --------------------------------------------------------
// Owns the live toasts and the queue's clock. `now` is seconds on
// the app's clock (the same clock the chat log and the idle
// tracker read); the queue never reads a clock itself.
class ToastQueue {
public:
    ToastQueue() = default;

    // The live toasts, oldest first. Empty before any post.
    std::vector<Toast> visible() const;
    // visible().size().
    int count() const { return static_cast<int>(visible().size()); }

    // Post a toast. A live toast with the same kind and text is
    // refreshed (posted time + lifetime) instead of duplicated;
    // a new toast at the cap drops the oldest live one. Refuses
    // an empty text, a non-finite `now` or lifetime, a lifetime
    // <= 0, or a `now` behind the queue's clock. Returns false
    // on refusal, leaving the queue alone.
    bool post(ToastKind kind, const std::string& text, double now,
              double lifetime_s = kDefaultToastLifetimeS);

    // Prune expired toasts (age >= lifetime — the boundary is
    // exclusive). Refuses a `now` behind the queue's clock,
    // leaving the queue alone. Returns false on refusal.
    bool tick(double now);

    // Clear every toast, live or expired.
    void dismiss_all();

    const std::string& last_error() const { return last_error_; }

private:
    // Drop the toasts whose age at `now` is >= their lifetime.
    void prune(double now);
    // True while `toast` is live at `now` (age < lifetime).
    static bool is_live(const Toast& toast, double now);

    std::vector<Toast> toasts_;
    // The latest `now` the queue has seen; the backwards-clock
    // refusals compare against it. Unset until the first
    // post() / tick().
    double last_seen_now_ = 0.0;
    bool clock_set_ = false;
    std::string last_error_;
};

}  // namespace lpoculus
