// xr_nametag_store.h — name-tag options persistence in
// linkpoint-oculus (M11.2, Dec 4, 2026).
//
// The M10.7 name-tag options used to live in memory only: a
// wearer who hid the tags, pulled the cutoff in to 16 m, or
// turned the speaking highlight off lost all of it at the
// next launch, and the viewer silently came back up on the
// defaults. This module persists them across runs, on the
// M6.2 ComfortSettingsStore pattern:
//
//   * File: nametag_options.txt, one "key=value" line per
//     setting, in the per-user app-data dir:
//       Windows: %LOCALAPPDATA%\Linkpoint\nametag_options.txt
//       Linux console build: ~/.local/share/linkpoint/nametag_options.txt
//     (same parent as the comfort settings file). No secrets
//     ever live in it — three shell preferences.
//   * Lines, in this fixed order on save:
//       show_tags=1
//       max_distance_m=32
//       speaking_highlight=1
//     The distance is written with 17 significant digits, so
//     a save / load round-trip is exact — what was set is
//     what comes back, bit for bit.
//   * Default: a missing file starts on the M10.7 defaults
//     (not an error). Malformed lines and unknown keys are
//     ignored; a bad value leaves that one setting alone and
//     never touches the others. Every value is applied through
//     the NameTagOptions setters, so the file can never smuggle
//     in a value the setters would refuse (an out-of-range
//     distance, a NaN) — the file is data, the setters are the
//     gate. A later valid line for the same key wins over an
//     earlier one; a later invalid line does not clobber the
//     earlier valid one.
//   * Write-through: every successful setter saves
//     immediately, so a crash right after changing a setting
//     still leaves the new choice on disk. A refused setter
//     returns false, leaves the options untouched, and does
//     not rewrite the file.
//
// The store owns the options; the name-tag panel (M10.7,
// bound to the store since M16.2) and the mirror window
// edit through it (their leg is Windows-gated). Nothing
// here calls OpenXR, nothing renders,
// and nothing talks to the grid — persistence is the only job.
// All of it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET
// until a Windows + Rift run proves it against a real user.
#pragma once

#include <string>

#include "linkpoint_oculus/xr_nametag.h"

namespace lpoculus {

// Owns the name-tag display options and persists them to a
// plain-text file. `file_path` is where the options are
// persisted; "" means in-memory only (no file is read or
// written). A missing file starts on the M10.7 defaults.
class NameTagOptionsStore {
public:
    explicit NameTagOptionsStore(std::string file_path = "");
    ~NameTagOptionsStore() = default;
    NameTagOptionsStore(const NameTagOptionsStore&) = delete;
    NameTagOptionsStore& operator=(const NameTagOptionsStore&) = delete;

    // The owned options (read-only here; mutate through the
    // setters below so the change is persisted).
    const NameTagOptions& options() const { return options_; }
    const std::string& file_path() const { return file_path_; }

    // One delegate per NameTagOptions setter. Each returns the
    // setter's result; on success the file is rewritten
    // immediately (write-through). On refusal the options are
    // untouched and the file is not rewritten.
    bool set_show_tags(bool show);
    bool set_max_distance_m(double distance_m);
    bool set_speaking_highlight(bool highlight);

    // Restore every option to its default and persist that.
    void reset();

    // Write the current options to the file now. Returns false
    // when there is no file path or the write failed; the
    // in-memory options are authoritative either way.
    bool save();

    // Default persistence path (see the header comment).
    static std::string default_nametag_options_path();

private:
    void load();

    std::string file_path_;
    NameTagOptions options_;
};

}  // namespace lpoculus
