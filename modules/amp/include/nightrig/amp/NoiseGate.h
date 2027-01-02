#pragma once
#include "nightrig/core/Platform.h"
#include <cmath>

namespace nightrig::amp {

/** Input gate against hum and hiss between notes. */
class NoiseGate {
public:
    static constexpr float kOffDb = -89.9f;      // at or below: always open
    void prepare(double sampleRate) noexcept {
        sr_ = sampleRate;
        release_ = static_cast<float>(std::exp(-1.0 / (0.020 * sr_)));
        openRate_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.0008 * sr_)));
        closeRate_ = static_cast<float>(1.0 - std::exp(-1.0 / (0.060 * sr_)));
    }
    void reset() noexcept { env_ = 0.0f; gain_ = 1.0f; hold_ = 0; }
    /** The gain for the sample x. holdSeconds must span the longest period of the instrument. */
    float gain(float x, float thresholdDb, double holdSeconds = 0.030) noexcept {
        const float a = std::fabs(x);
        env_ = a > env_ ? a : release_ * env_;
        if (thresholdDb <= kOffDb) { gain_ += openRate_ * (1.0f - gain_); return gain_; }
        const float open = dbToGain(thresholdDb), close = open * 0.5f; // 6 dB hysteresis
        if (env_ > open) hold_ = static_cast<int>(holdSeconds * sr_);
        else if (env_ > close && hold_ > 0) {} // between the thresholds: stay as is
        else if (hold_ > 0) --hold_;
        const bool isOpen = hold_ > 0;
        gain_ += (isOpen ? openRate_ : closeRate_) * ((isOpen ? 1.0f : 0.0f) - gain_);
        return gain_;
    }
private:
    double sr_ = 48000.0;
    float env_ = 0.0f, gain_ = 1.0f, release_ = 0.0f, openRate_ = 0.0f, closeRate_ = 0.0f;
    int hold_ = 0;
};

} // namespace nightrig::amp
