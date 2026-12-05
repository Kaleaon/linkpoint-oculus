// xr_panel_manager.h — M11 panel manager.
//
// The M11.5 logic half: one open panel at a time. The shell
// has thirteen plain in-VR panels by now (settings, teleport,
// chat, friends, help, mute, gesture picker, canned phrases,
// region, name tags, chat scope, avatar details, onboarding),
// and until now each one tracked its own visibility flag
// alone — nothing stopped two of them being open at once,
// and nothing in the app knew which panel (if any) was
// open. The PanelManager is the single owner of that state:
//   * The app registers each panel once, by PanelId, and
//     the manager hides it at registration, so nothing is
//     open until the app opens it — registration establishes
//     the one-open invariant instead of hoping the app
//     remembered to hide everything at startup.
//   * open(id) closes the panel that is already open (if
//     any) and opens the requested one; opening the panel
//     that is already open is a no-op. close() closes
//     whatever is open; close_panel(id) closes only that
//     panel. current() is the open panel, or kNone.
//   * current() is always truthful about the panels: a
//     panel can still hide itself — its own Close row sets
//     its flag directly, the way every panel on the M7.1
//     pattern does — and current() notices the next time it
//     is asked (the recorded panel reports not visible, so
//     the manager drops it to kNone instead of claiming a
//     closed panel is open).
// Panels are registered two ways, because they do not all
// expose the same visibility API:
//   * register_panel() for the plain set_visible() /
//     visible() panels — the majority. The manager calls
//     set_visible(true/false) and reads visible().
//   * register_panel_with_show_hide() for panels with
//     richer show() / hide() — ChatPanel: show() marks the
//     log read and emits kOpened, hide() emits kClosed, so
//     registering it through the plain form would silently
//     skip the read-marking the panel promises. Use the
//     show/hide form for it.
//   * register_slot() for anything else, as raw callbacks
//     — the app passes its own show / hide / is_visible
//     lambdas. That is the route for panels whose open path
//     takes an argument or a mode, if the app ever wants
//     them managed.
// Two panels deliberately stay OUTSIDE the manager, and
// that is a design decision, not an oversight:
//   * LogoutFlow: opening it picks a mode (logout vs quit)
//     at open time, which open(id) cannot express — the
//     flow keeps its own request_logout() / request_quit()
//     open path and its own confirming state.
//   * ObjectContextMenu: it opens for a specific object,
//     which open(id) cannot express either — the M11.1
//     router opens it from the pick event.
// The manager never renders and never talks to the grid:
// it only flips visibility flags the panels already own,
// and emits kOpened / kClosed events in order (a displaced
// panel's kClosed comes before the new panel's kOpened).
// Nothing here calls OpenXR. All of it is
// UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until a
// Windows + Rift run proves it against a real headset. The
// Filament leg that draws the panels is Windows-gated.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace lpoculus {

// --- Panel ids --------------------------------------------------------
// One id per plain panel the app can open by id alone.
// kNone is "no panel open", never a registrable panel.
enum class PanelId : int {
    kNone = -1,
    kSettings = 0,
    kTeleport = 1,
    kChat = 2,
    kFriends = 3,
    kHelp = 4,
    kMute = 5,
    kGesturePicker = 6,
    kCannedPhrases = 7,
    kRegion = 8,
    kNameTag = 9,
    kChatScope = 10,
    kAvatarDetails = 11,
    kOnboarding = 12,
};

// --- Manager events ---------------------------------------------------
// One event per panel the call opened or closed, in order.
// kOpened carries the panel that opened; kClosed the panel
// that closed. A refused call leaves the list empty.
enum class PanelManagerEventKind : int {
    kOpened = 0,
    kClosed = 1,
};

struct PanelManagerEvent {
    PanelManagerEventKind kind = PanelManagerEventKind::kOpened;
    PanelId id = PanelId::kNone;
};

// --- One registered panel ---------------------------------------------
// The callbacks the manager drives: show/hide flip the
// panel's own visibility flag, is_visible reads it back.
// The panel itself is the app's, held non-owning through
// the callbacks — the manager never owns a panel.
struct PanelSlot {
    PanelId id = PanelId::kNone;
    std::string name;
    std::function<void()> show;
    std::function<void()> hide;
    std::function<bool()> is_visible;
};

// --- Panel manager ----------------------------------------------------
// Owns which panel (if any) is open. Panels are the app's,
// held non-owning through the registered callbacks.
// events() returns this call's events after open() /
// close() / close_panel(); a refused call leaves the panel
// state alone and sets last_error.
class PanelManager {
public:
    // Register a panel under `id` with raw callbacks.
    // Refuses kNone, an id already registered, or a null
    // callback. Hides the panel as part of registration,
    // so nothing is open until the app opens it.
    // Returns true when the panel registered.
    bool register_slot(PanelId id, std::function<void()> show,
                       std::function<void()> hide,
                       std::function<bool()> is_visible);

    // Register a plain set_visible() / visible() panel
    // (settings, teleport, friends, help, mute, gesture
    // picker, canned phrases, region, name tags, chat
    // scope, avatar details, onboarding). Refuses a null
    // panel; the register_slot() refusals apply. Hides the
    // panel as part of registration. Do NOT use this form
    // for ChatPanel — use register_panel_with_show_hide(),
    // or its show() read-marking is skipped.
    template <typename Panel>
    bool register_panel(PanelId id, Panel* panel) {
        if (panel == nullptr) {
            last_error_ = "register_panel: null panel";
            return false;
        }
        return register_slot(
            id, [panel]() { panel->set_visible(true); },
            [panel]() { panel->set_visible(false); },
            [panel]() { return panel->visible(); });
    }

    // Register a panel with richer show() / hide() —
    // ChatPanel: show() marks the log read and emits
    // kOpened, hide() emits kClosed. Refuses a null panel;
    // the register_slot() refusals apply. Hides the panel
    // as part of registration.
    template <typename Panel>
    bool register_panel_with_show_hide(PanelId id, Panel* panel) {
        if (panel == nullptr) {
            last_error_ = "register_panel_with_show_hide: null panel";
            return false;
        }
        return register_slot(
            id, [panel]() { (void)panel->show(); },
            [panel]() { (void)panel->hide(); },
            [panel]() { return panel->visible(); });
    }

    // Open `id`: closes the panel that is already open (if
    // any — its kClosed event comes first) and opens the
    // requested one. Opening the panel that is already open
    // is a no-op success with no events. Refuses kNone and
    // an unregistered id, leaving the open panel alone.
    // Returns true when the panel is open afterwards.
    bool open(PanelId id);

    // Close whatever is open. Refuses when nothing is
    // open. Returns true when nothing is open afterwards
    // (a panel that already hid itself still counts as
    // closed — it just emits no kClosed, since the manager
    // did not close it).
    bool close();

    // Close only `id`. Refuses when that panel is not the
    // open one, leaving the open panel alone. Returns true
    // when `id` is closed afterwards.
    bool close_panel(PanelId id);

    // The open panel, or kNone. Reconciles first: a panel
    // that hid itself (its own Close row) is dropped, so
    // this never claims a closed panel is open.
    PanelId current() const;

    // True when `id` is the open panel.
    bool is_open(PanelId id) const { return current() == id; }

    // True when `id` is registered (kNone never is).
    bool registered(PanelId id) const { return find(id) != nullptr; }

    // How many panels are registered.
    int registered_count() const {
        return static_cast<int>(slots_.size());
    }

    const std::vector<PanelManagerEvent>& events() const { return events_; }
    const std::string& last_error() const { return last_error_; }

    static const char* panel_name(PanelId id);
    static const char* event_name(PanelManagerEventKind kind);

private:
    const PanelSlot* find(PanelId id) const;
    PanelSlot* find(PanelId id);
    // Drop a recorded current_ whose panel reports not
    // visible (it hid itself). No-op when nothing is
    // recorded or the panel is still visible.
    void reconcile() const;
    // Hide the recorded current panel, if it is visible,
    // recording a kClosed event. No-op when nothing is
    // recorded or the panel is already hidden. Leaves
    // current_ alone — the caller sets it.
    void hide_current();

    std::vector<PanelSlot> slots_;
    mutable PanelId current_ = PanelId::kNone;
    std::string last_error_;
    std::vector<PanelManagerEvent> events_;
};

}  // namespace lpoculus
