#pragma once
#include <algorithm>
#include "Platform.h"
#include <cmath>

namespace nightrig {

/** Peak envelope follower with separate attack/release, output in dB. RT-safe. */
class EnvelopeFollower {
public:
    void prepare(double sampleRate) noexcept { sr_ = sampleRate; setTimes(attackMs_, releaseMs_); reset(); }
    void setTimes(float attackMs, float releaseMs) noexcept {
        attackMs_ = attackMs; releaseMs_ = releaseMs;
        att_ = coeff(attackMs); rel_ = coeff(releaseMs);
    }
    void reset() noexcept { env_ = 0.0f; }
    inline float process(float x) noexcept {
        const float a = std::fabs(x);
        env_ = a > env_ ? att_ * env_ + (1.0f - att_) * a : rel_ * env_ + (1.0f - rel_) * a;
        return env_;
    }
    float levelDb() const noexcept { return gainToDb(env_, -120.0f); }
private:
    float coeff(float ms) const noexcept {
        const double t = std::max(0.01, static_cast<double>(ms)) * 0.001 * sr_;
        return static_cast<float>(std::exp(-1.0 / t));
    }
    double sr_ = 48000.0;
    float attackMs_ = 10.0f, releaseMs_ = 100.0f, att_ = 0.0f, rel_ = 0.0f, env_ = 0.0f;
};

} // namespace nightrig
