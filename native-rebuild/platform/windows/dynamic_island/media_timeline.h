#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace lume::platform::windows {
inline double MediaPlaybackRate(double rate) {
    return std::isfinite(rate) && rate >= 0 && rate <= 32 ? rate : 1.;
}
// Times are absolute Windows 100 ns ticks. A player's seekable interval
// may be shorter than its full duration, for instance in a live stream.
inline std::optional<std::int64_t> MediaSeekTicks(std::int64_t start,std::int64_t end,
    std::int64_t first,std::int64_t last,double seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 604800 || start >= end || first >= last)
        return {};
    const auto low = (std::max)(start,first), high = (std::min)(end,last);
    if (low >= high) return {};
    const auto offset = static_cast<std::int64_t>(std::llround(seconds*10000000.));
    if (start > (std::numeric_limits<std::int64_t>::max)()-offset) return {};
    return std::clamp(start+offset,low,high);
}
struct MediaTimelineReading {
    double position = 0, duration = 0;
    bool known = false;
};

// SMTC's default timestamp is the Windows epoch, not the start of a song.
// Total length alone does not make that an advancing playback timeline.
inline MediaTimelineReading ReadMediaTimeline(double duration, double position,
    double timestampAge, bool timestampPresent, bool playing, double rate = 1) {
    MediaTimelineReading result;
    if (std::isfinite(duration) && duration > 0 && duration <= 604800) result.duration = duration;
    if (!timestampPresent || !std::isfinite(timestampAge) || timestampAge < -1 ||
        !std::isfinite(position) || position < 0 || position > 604800) return result;
    if (playing) position += (std::max)(0.0, timestampAge)*MediaPlaybackRate(rate);
    if (!std::isfinite(position) || position > 604800) return result;
    result.position = result.duration > 0 ? (std::min)(position, result.duration) : position;
    result.known = true;
    return result;
}
}
