#pragma once
#include <algorithm>
#include <cmath>

namespace nightrig {

/** Mono listening signal for detectors. Normally the mean of both sides. When the sides nearly
    cancel (opposite polarity) their difference is added, so a loud track never reads as silence.
    One continuous signal: a hit cannot trigger twice. */
class MonoKey {
public:
    void prepare(double sampleRate) noexcept { fall_ = std::exp(-1.0 / (0.050 * sampleRate)); reset(); }
    void reset() noexcept { mid_ = side_ = 0.0; }
    double process(double left, double right) noexcept {
        const double m = 0.5 * (left + right), s = 0.5 * (left - right);
        mid_ = std::max(m * m, fall_ * mid_); // peak power of each, held for a moment
        side_ = std::max(s * s, fall_ * side_);
        if (side_ <= 4.0 * mid_ || side_ < 1e-12) return m; // normal stereo, also a single side
        const double t = std::min(1.0, (side_ - 4.0 * mid_) / (12.0 * mid_ + 1e-30)); // all of it 12 dB above the mean
        return m + t * t * (3.0 - 2.0 * t) * s;
    }
private:
    double fall_ = 0.0, mid_ = 0.0, side_ = 0.0;
};

} // namespace nightrig
