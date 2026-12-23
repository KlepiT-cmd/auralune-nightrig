#pragma once
#include <algorithm>
#include <cmath>

namespace nightrig {

/** Linear-ramp parameter smoother (click-free parameter changes, CLAUDE.md §7).
    Allocation-free, real-time safe. */
class LinearSmoother {
public:
    void prepare(double sampleRate, double rampSeconds) noexcept {
        rampLength_ = std::max(1, static_cast<int>(sampleRate * rampSeconds));
        setImmediate(target_);
    }
    void setImmediate(float v) noexcept { current_ = target_ = v; remaining_ = 0; step_ = 0.0f; }
    void setTarget(float v) noexcept {
        if (!(v < target_) && !(v > target_)) return; // exact compare without -Wfloat-equal
        target_ = v;
        remaining_ = rampLength_;
        step_ = (target_ - current_) / static_cast<float>(remaining_);
    }
    float next() noexcept {
        if (remaining_ <= 0) return current_;
        if (--remaining_ == 0) current_ = target_;
        else current_ += step_;
        return current_;
    }
    /** Advance n samples at once (for sub-block coefficient updates). */
    float skip(int n) noexcept {
        if (remaining_ <= 0) return current_;
        if (n >= remaining_) { remaining_ = 0; current_ = target_; }
        else { remaining_ -= n; current_ += step_ * static_cast<float>(n); }
        return current_;
    }
    bool isSmoothing() const noexcept { return remaining_ > 0; }
    int remaining() const noexcept { return remaining_; } // samples until the target is reached
    float current() const noexcept { return current_; }
    float target() const noexcept { return target_; }
private:
    float current_ = 0.0f, target_ = 0.0f, step_ = 0.0f;
    int remaining_ = 0, rampLength_ = 1;
};

/** Smoother operating in the log domain (frequencies, Q). */
class LogSmoother {
public:
    void prepare(double sampleRate, double rampSeconds) noexcept { lin_.prepare(sampleRate, rampSeconds); }
    void setImmediate(float v) noexcept { lin_.setImmediate(std::log(std::max(v, 1e-9f))); }
    void setTarget(float v) noexcept { lin_.setTarget(std::log(std::max(v, 1e-9f))); }
    float skip(int n) noexcept { return std::exp(lin_.skip(n)); }
    float current() const noexcept { return std::exp(lin_.current()); }
    bool isSmoothing() const noexcept { return lin_.isSmoothing(); }
private:
    LinearSmoother lin_;
};

} // namespace nightrig
