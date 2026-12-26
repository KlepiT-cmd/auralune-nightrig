// A DrivePedal for each side with everything a full-range instrument effect needs around it:
// oversampling, latency padding, parallel mix and click-free switching.
#pragma once
#include "nightrig/core/Oversampler.h"
#include "nightrig/pedals/FrontPedals.h"
#include "nightrig/pedals/SpacePedals.h"
#include <atomic>

namespace nightrig::pedals {

class DriveSection {
public:
    static constexpr int kChunk = 32;        // longest block process() takes
    struct Settings { int type = 0; double drive = 4.0, tone = 6.0, level = 5.0, mix = 1.0; }; // knobs 0..10, mix 0..1
    DriveSection(const DriveModel* models, int count) noexcept : drive_{ DrivePedal(models, count), DrivePedal(models, count) } {}
    void prepare(double sampleRate);
    void reset(bool on, QualityMode quality, const Settings& s) noexcept;
    /** Runs oversampled only while it is heard; the direct path is always delayed by latency(). */
    void process(double* const* x, int nch, int n, bool on, QualityMode quality, const Settings& s) noexcept;
    /** The same in every quality mode: the longest path sets it. */
    int latency() const noexcept { return latency_.load(std::memory_order_relaxed); }
private:
    void start(QualityMode quality, int type) noexcept;
    void render(double* const* x, int nch, int n, const Settings& s) noexcept;
    double sr_ = 48000.0;
    std::array<Oversampler, 2> over_;
    std::array<DrivePedal, 2> drive_;
    std::array<DelayLine, 2> direct_, align_;
    LinearSmoother active_, mix_;
    std::atomic<int> latency_{ 0 }; // read by the host's thread as well
    int factor_ = 0, warmUp_ = 0;
    bool running_ = false, snap_ = true;
};

} // namespace nightrig::pedals
