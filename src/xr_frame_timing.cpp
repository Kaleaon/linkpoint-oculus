// xr_frame_timing.cpp — M6 frame timing / performance HUD
// (see xr_frame_timing.h).
#include "linkpoint_oculus/xr_frame_timing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace lpoculus {

namespace {

// The target interval is a display refresh period: 1/240 s
// (a 240 Hz panel) at the fast end, 1/10 s (10 Hz) at the
// slow end. Anything outside that is not a refresh period —
// it is a unit error or a nonsense value — so the setter
// refuses it rather than recording it.
bool valid_target_interval(double interval_s) {
    return std::isfinite(interval_s) && interval_s >= 1.0 / 240.0 &&
           interval_s <= 1.0 / 10.0;
}

// The p95 index into a sorted window of n durations:
// nearest-rank, ceil(0.95 * n) - 1, so the p95 of a window
// where 5% or fewer frames are slow is still a fast frame.
size_t p95_index(size_t n) {
    const size_t rank =
        static_cast<size_t>(std::ceil(0.95 * static_cast<double>(n)));
    return rank == 0 ? 0 : rank - 1;
}

}  // namespace

bool FrameTiming::set_target_interval_s(double interval_s) {
    if (!valid_target_interval(interval_s)) {
        last_error_ = "target interval must be 1/240 to 1/10 s";
        return false;
    }
    target_interval_s_ = interval_s;
    return true;
}

bool FrameTiming::record_frame(double dt_s) {
    if (!std::isfinite(dt_s) || dt_s <= 0.0) {
        last_error_ = "frame duration must be finite and positive";
        return false;
    }
    if (dt_s > 2.0 * target_interval_s_) ++dropped_;
    window_.push_back(dt_s);
    if (window_.size() > static_cast<size_t>(kWindowFrames)) {
        window_.pop_front();
    }
    ++frame_count_;
    return true;
}

void FrameTiming::reset() {
    window_.clear();
    frame_count_ = 0;
    dropped_ = 0;
}

double FrameTiming::mean_frame_time_ms() const {
    if (window_.empty()) return 0.0;
    double sum = 0.0;
    for (double dt : window_) sum += dt;
    return sum / static_cast<double>(window_.size()) * 1000.0;
}

double FrameTiming::p95_frame_time_ms() const {
    if (window_.empty()) return 0.0;
    std::vector<double> sorted(window_.begin(), window_.end());
    std::sort(sorted.begin(), sorted.end());
    return sorted[p95_index(sorted.size())] * 1000.0;
}

double FrameTiming::fps() const {
    const double mean_ms = mean_frame_time_ms();
    if (mean_ms <= 0.0) return 0.0;
    return 1000.0 / mean_ms;
}

std::string FrameTiming::hud_line() const {
    if (window_.empty()) return "no frames yet";
    char buf[128];
    std::snprintf(buf, sizeof(buf),
                  "frame %.1f ms mean, %.1f ms p95, %.1f fps, %llu dropped",
                  mean_frame_time_ms(), p95_frame_time_ms(), fps(),
                  static_cast<unsigned long long>(dropped_));
    return std::string(buf);
}

}  // namespace lpoculus
