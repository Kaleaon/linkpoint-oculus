// tos_acceptance.h — in-app Terms of Service acceptance + critical-message
// record for linkpoint-oculus (M1, TPV Directory 3-gap fix).
//
// The family contract (Android LoginScreen / Prefs, Linux
// docs/TPV-COMPLIANCE-PARAMETERS.md §3, base linkpoint_base.h "TPV
// 3-gap fix" comment) is: the base asserts agree_to_tos /
// read_critical from the two LpLoginRequest fields and nothing else,
// so the SHELL must supply them only from real user action:
//
//   * tos_accepted — 1 ONLY when the user has actually been shown
//     THIS grid's Terms of Service in-app and explicitly accepted
//     them. Per-grid, PERSISTED across restarts (Android Prefs key
//     "tos_accepted_<grid>", Linux QSettings "tos/tos_accepted_<grid>").
//     Keyed by the grid KEY, never the label or login URL. A blank
//     grid key is never accepted (lookup false, set no-op).
//     Unchecking the box clears it; switching grids re-reads that
//     grid's key.
//   * critical_read — 1 ONLY after the grid's critical message has
//     actually been displayed to the user THIS SESSION. A `critical`
//     login refusal surfaces the grid's message verbatim (the base's
//     describe-failure text is label + " " + grid text); the shell
//     shows it, records the grid as shown, and the retry may then
//     assert 1. Session-only: NEVER persisted — a new session starts
//     with no grid marked.
//
// The ToS LINK shown is terms_url(grid_key): Agni/Aditi point at
// Linden Lab's Second Life terms (Grid.termsUrl); a grid with no
// terms URL shows the fallback line "Before logging in, read the
// Terms of Service published by <grid> on its website." and the
// checkbox still gates. This module carries the same table the
// base documents as the local fallback; since M19.33 the bridge
// also resolves lp_grid_terms_url when the loaded DLL exports it
// (BaseBridge::grid_terms_url, kNotLinked when absent), so a real
// DLL's answer can be preferred without breaking older DLLs.
//
// The gate is enforced TWICE, as Android does: the mirror window
// blocks the Log in button until the box is ticked for the selected
// grid, AND LoginController refuses to start a login whose request
// carries tos_accepted == 0 (state kTosNotAccepted).
//
// This module is platform-independent and harness-proven. The
// persistence file is a plain text file, one "gridkey=1" line per
// accepted grid, in the per-user app-data dir:
//   Windows: %LOCALAPPDATA%\Linkpoint\tos_accepted.txt
//   Linux console build: ~/.local/share/linkpoint/tos_accepted.txt
// (same parent as the diagnostics bug-reports/ dir). No secrets
// ever live in it — only grid keys and a 1.
#pragma once

#include <map>
#include <set>
#include <string>

#include "linkpoint_oculus/base_bridge.h"

namespace lpoculus {

// Second Life Terms of Service URL (Grid.termsUrl for Agni/Aditi
// in base Login.kt). The Linden Lab terms page the login screen
// links to before acceptance.
inline constexpr const char* kSlTermsUrl =
    "https://lindenlab.com/legal/second-life-terms-and-conditions";

// The not-Linden-Lab disclosure, verbatim from the Android login
// screen (LoginScreen.kt) and Settings/About header (MoreScreens.kt)
// — the same wording as the README. Shown on the login surface.
inline constexpr const char* kNotLindenLabDisclosure =
    "Linkpoint is an open-source third-party viewer. It is not made "
    "by, affiliated with, or endorsed by Linden Lab. Second Life is "
    "a trademark of Linden Lab.";

// Where this grid's Terms of Service can be read, per
// Grid.termsUrl. Agni and Aditi return kSlTermsUrl; every other
// grid key (osgrid, kitely, local, custom, unknown, NULL, "")
// returns "". Never NULL. The shell shows the link when non-empty
// and the fallback line when empty; the checkbox gates either way.
const char* terms_url(const char* grid_key);

// Bridge-first terms URL (M19.34): when the loaded DLL exports
// lp_grid_terms_url its answer wins verbatim — including "" (the
// grid has no terms page; the fallback line applies). Only when
// the surface is absent (kNotLinked) or refuses does the local
// terms_url table above answer, so an older DLL behaves exactly
// as before and a newer base can correct the table without a
// shell rebuild.
std::string terms_url_for(const BaseBridge& bridge,
                          const char* grid_key);

class TosAcceptance {
public:
    // `file_path` is where accepted grids are persisted; "" means
    // in-memory only (no file is read or written). A missing file
    // starts empty; malformed lines are skipped on load.
    explicit TosAcceptance(std::string file_path = "");
    ~TosAcceptance() = default;
    TosAcceptance(const TosAcceptance&) = delete;
    TosAcceptance& operator=(const TosAcceptance&) = delete;

    // Per-grid persisted acceptance. Blank grid key (NULL or ""):
    // lookup is false, set is a no-op.
    bool tos_accepted(const char* grid_key) const;
    void set_tos_accepted(const char* grid_key, bool accepted);

    // Session-only critical-message record. Blank grid key:
    // lookup is false, mark is a no-op. reset_session() clears
    // ONLY this record — persisted ToS acceptance is untouched.
    bool critical_shown(const char* grid_key) const;
    void mark_critical_shown(const char* grid_key);
    void reset_session();

    // The login gate: true exactly when this grid's ToS has been
    // accepted in-app. critical_read is asserted separately from
    // critical_shown() on the retry after a refusal.
    bool can_log_in(const char* grid_key) const {
        return tos_accepted(grid_key);
    }

    const std::string& file_path() const { return file_path_; }

    // Default persistence path (see the header comment).
    static std::string default_tos_accepted_path();

private:
    void load();
    void save();

    static bool is_blank(const char* key) { return key == nullptr || *key == '\0'; }

    std::string file_path_;
    std::map<std::string, bool> accepted_;  // accepted grids only
    std::set<std::string> critical_shown_;  // session-only
};

}  // namespace lpoculus
