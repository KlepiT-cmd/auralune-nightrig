#include "nightrig/pedals/DriveSection.h"
#include <algorithm>
#include <array>

namespace nightrig::pedals {

void DriveSection::prepare(double sampleRate) {
    sr_ = sampleRate;
    int longest = 0; // stored once at the end: the host may ask meanwhile
    for (auto q : { QualityMode::Eco, QualityMode::Normal, QualityMode::Ultra })
        longest = std::max(longest, Oversampler::latencyForFactor(oversamplingFactor(q, sr_)));
    active_.prepare(sr_, 0.015);
    mix_.prepare(sr_, 0.030);
    for (auto& o : over_) o.prepare(kChunk);
    latency_.store(longest, std::memory_order_relaxed);
    for (auto* set : { &direct_, &align_ }) for (auto& l : *set) l.prepare(longest + 4);
}

void DriveSection::start(QualityMode quality, int type) noexcept {
    factor_ = oversamplingFactor(quality, sr_);
    for (auto& o : over_) o.setFactor(factor_);
    for (auto& d : drive_) { d.setSampleRate(sr_ * factor_); d.reset(true, type); }
    for (auto& l : align_) l.clear();
    warmUp_ = latency() + static_cast<int>(0.005 * sr_);
    running_ = true;
}

void DriveSection::reset(bool on, QualityMode quality, const Settings& s) noexcept {
    for (auto& l : direct_) l.clear();
    start(quality, s.type);
    running_ = on;
    warmUp_ = 0;
    active_.setImmediate(on ? 1.0f : 0.0f);
    snap_ = true;
}

// A quality change fades to the direct sound, rebuilds the oversampler and fades back in.
// The block is split where a fade or the warm-up ends, so the switch falls on the same sample at any block size.
void DriveSection::process(double* const* x, int nch, int n, bool on, QualityMode quality, const Settings& s) noexcept {
    mix_.setTarget(static_cast<float>(s.mix));
    if (snap_) { mix_.setImmediate(mix_.target()); snap_ = false; }
    const int wanted = oversamplingFactor(quality, sr_);
    for (int done = 0; done < n;) {
        if (!active_.isSmoothing() && active_.current() <= 0.0f) {
            if (!on) running_ = false;
            else if (!running_ || factor_ != wanted) start(quality, s.type);
        }
        const bool heard = on && factor_ == wanted;
        active_.setTarget(heard && warmUp_ == 0 ? 1.0f : 0.0f);
        int len = n - done;
        if (active_.isSmoothing()) len = std::min(len, active_.remaining());
        if (warmUp_ > 0) len = std::min(len, warmUp_);
        double* part[2] = { x[0] + done, nch > 1 ? x[1] + done : nullptr };
        render(part, nch, len, s);
        warmUp_ -= std::min(len, warmUp_);
        done += len;
    }
}

void DriveSection::render(double* const* x, int nch, int n, const Settings& s) noexcept {
    constexpr double kVolts = 1.5; // full scale at the input of the circuit
    std::array<std::array<double, kChunk>, 2> wet{};
    if (running_) {
        const int extra = latency() - over_[0].latencySamples();
        for (int c = 0; c < nch; ++c) {
            const auto k = static_cast<size_t>(c);
            double* v = over_[k].upsample(x[c], n);
            const int m = n * factor_;
            for (int i = 0; i < m; ++i) v[i] *= kVolts;
            drive_[k].process(v, m, true, s.type, s.drive, s.tone, s.level);
            for (int i = 0; i < m; ++i) v[i] /= kVolts;
            over_[k].downsample(wet[k].data(), n);
            for (int i = 0; i < n; ++i) { align_[k].push(static_cast<float>(wet[k][static_cast<size_t>(i)])); wet[k][static_cast<size_t>(i)] = align_[k].at(extra); }
        }
    }
    for (int i = 0; i < n; ++i) {
        const double t = active_.next(), blend = mix_.next() * t * t * (3.0 - 2.0 * t);
        for (int c = 0; c < nch; ++c) {
            const auto k = static_cast<size_t>(c);
            direct_[k].push(static_cast<float>(x[c][i]));
            const double dry = direct_[k].at(latency());
            x[c][i] = dry + blend * (wet[k][static_cast<size_t>(i)] - dry);
        }
    }
}

} // namespace nightrig::pedals
