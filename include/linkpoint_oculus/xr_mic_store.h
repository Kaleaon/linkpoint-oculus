// xr_mic_store.h — mic state persistence in
// linkpoint-oculus (M16.1, Dec 5, 2026).
//
// The M10.2 mic state used to live in memory only: a
// wearer who muted the mic or switched to push-to-talk
// lost both at the next launch, and the viewer silently
// came back up open and unmuted. This module persists
// them across runs, on the M6.2 ComfortSettingsStore
// pattern — the same pattern the name-tag options
// (M11.2) and the diagnostics toggle (M1) already use:
//
//   * File: mic_state.txt, one "key=value" line per
//     setting, in the per-user app-data dir:
//       Windows: %LOCALAPPDATA%\Linkpoint\mic_state.txt
//       Linux console build: ~/.local/share/linkpoint/mic_state.txt
//     (same parent as the comfort settings file). No secrets
//     ever live in it — two shell preferences.
//   * Lines, in this fixed order on save:
//       muted=0
//       mode=open
//     The mode is written as the word "open" /
//     "push-to-talk", not a number, so the file reads
//     like the choice it holds.
//   * Default: a missing file starts on the M10.2
//     defaults (open, unmuted — not an error).
//     Malformed lines and unknown keys are ignored; a
//     bad value leaves that one setting alone and never
//     touches the other. Every value is applied through
//     the MicState setters' own gates (the mode setter
//     refuses anything that is not kOpen or
//     kPushToTalk), so the file can never smuggle in a
//     value the setters would refuse — the file is data,
//     the setters are the gate. A later valid line for
//     the same key wins over an earlier one; a later
//     invalid line does not clobber the earlier valid
//     one.
//   * Write-through: every successful setter saves
//     immediately, so a crash right after muting still
//     leaves the new choice on disk. A refused setter
//     returns false, leaves the values untouched, and
//     does not rewrite the file.
//   * The talk hold is never persisted: it is a live
//     button, not a choice — the wearer is not holding
//     anything across a relaunch.
//
// The store holds the persisted values; the MicState
// holds the live state. The app (M16.1) is the one
// caller that moves both: startup() applies the stored
// muted + mode to the wired mic, and the app's mic set
// calls write through to the store on success. Nothing
// here calls OpenXR, nothing captures audio, and
// nothing talks to the grid — persistence is the only
// job. All of it is UNVERIFIED-ON-WINDOWS /
// UNVERIFIED-ON-HEADSET until a Windows + Rift run
// proves it against a real user.
#pragma once

#include <string>

#include "linkpoint_oculus/xr_mic.h"

namespace lpoculus {

// Owns the persisted mic mute + mode and writes them
// to a plain-text file. `file_path` is where the state
// is persisted; "" means in-memory only (no file is
// read or written). A missing file starts on the M10.2
// defaults (open, unmuted).
class MicStateStore {
public:
    explicit MicStateStore(std::string file_path = "");
    ~MicStateStore() = default;
    MicStateStore(const MicStateStore&) = delete;
    MicStateStore& operator=(const MicStateStore&) = delete;

    // The persisted values (read-only here; mutate
    // through the setters below so the change is
    // persisted).
    bool muted() const { return muted_; }
    MicMode mode() const { return mode_; }
    const std::string& file_path() const { return file_path_; }

    // One delegate per MicState setter, for the two
    // persisted choices. Each returns the setter's
    // result; on success the file is rewritten
    // immediately (write-through). On refusal the values
    // are untouched and the file is not rewritten. The
    // mode setter refuses anything that is not kOpen or
    // kPushToTalk — the file can never smuggle in a bad
    // mode, and neither can a caller.
    bool set_muted(bool muted);
    bool set_mode(MicMode mode);

    // Write the current values to the file now. Returns
    // false when there is no file path or the write
    // failed; the in-memory values are authoritative
    // either way.
    bool save();

    // Default persistence path (see the header comment).
    static std::string default_mic_state_path();

private:
    void load();

    std::string file_path_;
    bool muted_ = false;
    MicMode mode_ = MicMode::kOpen;
};

}  // namespace lpoculus
