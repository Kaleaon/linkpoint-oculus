// xr_frame_timing.h — M6 frame timing / performance HUD.
//
// The M6.4 logic half: the rolling frame-time statistics the
// viewer keeps while it runs, and the one-line HUD string the
// mirror window prints (the in-headset HUD drawing is the
// Filament leg, Windows-gated). The frame loop calls
// record_frame() once per presented frame with the frame's
// duration in seconds; this class keeps the last 120 frames
// and answers:
//   * mean frame time (ms) and p95 frame time (ms) over the
//     window — p95 is the nearest-rank percentile: sort the
//     window ascending and take element ceil(0.95 * n) - 1,
//     so a few slow frames do not move it but a sustained
//     slow tail does.
//   * frames per second from the mean (1000 / mean_ms).
//   * the dropped-frame count: frames whose duration passed
//     2x the target interval — a frame that took two refresh
//     periods to present. The count is cumulative since
//     construction / reset(), not windowed: the HUD's dropped
//     number is the session's total, the way a dropped-frame
//     counter reads.
// The target interval defaults to 1/90 s (the Rift's 90 Hz
// refresh); the frame loop sets 1/80 s for a Rift S. A frame
// exactly 2x the target is NOT dropped — the boundary is
// exclusive, "past 2x".
// Before any frame is recorded the stats all read 0, fps
// reads 0, and hud_line() reads "no frames yet". Refused
// calls (a non-finite or non-positive frame duration, a
// target interval outside [1/240, 1/10] s) leave the state
// untouched and set last_error. reset() clears the window,
// the counts, and the dropped total.
// Nothing here calls OpenXR and nothing here talks to the
// grid: the frame durations come from the frame loop, which
// is Windows-gated — this is pure shell statistics. All of
// it is UNVERIFIED-ON-WINDOWS / UNVERIFIED-ON-HEADSET until
// a Windows + Rift run proves it against a real headset.
#pragma once

#include <cstdint>
#include <deque>
#include <string>

namespace lpoculus {

// --- Frame timing ---------------------------------------------------------
// Owns the rolling frame-time window and the dropped-frame
// count. Every mutating call that is refused leaves the state
// untouched and sets last_error.
class FrameTiming {
public:
    // Frames kept in the rolling window for the mean / p95.
    static constexpr int kWindowFrames = 120;
    // The default target interval: 1/90 s, the Rift's refresh.
    static constexpr double kDefaultTargetIntervalS = 1.0 / 90.0;

    FrameTiming() = default;

    // Set the target frame interval in seconds (the display's
    // refresh period — 1/90 for a Rift, 1/80 for a Rift S).
    // Refuses a non-finite interval or one outside
    // [1/240, 1/10] s (last_error set, the old interval kept).
    bool set_target_interval_s(double interval_s);

    // Record one presented frame of the given duration in
    // seconds. Refuses a non-finite or non-positive duration
    // (last_error set, nothing recorded). A frame whose
    // duration is past 2x the target interval increments the
    // dropped count. Only the last kWindowFrames durations
    // are kept for the mean / p95; older ones fall out of
    // the window (the dropped count keeps counting).
    bool record_frame(double dt_s);

    // Clear the window, the frame count, and the dropped
    // count. Always succeeds.
    void reset();

    // The target interval in seconds.
    double target_interval_s() const { return target_interval_s_; }
    // Total frames recorded since construction / reset().
    uint64_t frame_count() const { return frame_count_; }
    // Frames currently in the rolling window (at most
    // kWindowFrames).
    int window_frame_count() const {
        return static_cast<int>(window_.size());
    }
    // Frames recorded since construction / reset() whose
    // duration passed 2x the target interval.
    uint64_t dropped_frame_count() const { return dropped_; }

    // Mean frame time over the window, in milliseconds;
    // 0.0 with no frames recorded.
    double mean_frame_time_ms() const;
    // p95 frame time over the window, in milliseconds
    // (nearest-rank, see the header comment); 0.0 with no
    // frames recorded.
    double p95_frame_time_ms() const;
    // Frames per second from the mean frame time
    // (1000 / mean_ms); 0.0 with no frames recorded.
    double fps() const;

    // The one-line HUD string the mirror window prints:
    // "no frames yet" with no frames, otherwise
    // "frame <mean> ms mean, <p95> ms p95, <fps> fps,
    // <dropped> dropped" with one decimal on the times and
    // the fps. Example: "frame 11.1 ms mean, 11.1 ms p95,
    // 90.0 fps, 0 dropped".
    std::string hud_line() const;

    const std::string& last_error() const { return last_error_; }

private:
    double target_interval_s_ = kDefaultTargetIntervalS;
    std::deque<double> window_;  // frame durations, seconds
    uint64_t frame_count_ = 0;
    uint64_t dropped_ = 0;
    mutable std::string last_error_;
};

}  // namespace lpoculus
