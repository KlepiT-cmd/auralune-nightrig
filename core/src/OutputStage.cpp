#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig {

void OutputStage::prepare(double sampleRate, int maxBlock, int numChannels, int maxLatency) {
    sr_ = sampleRate;
    maxBlock_ = maxBlock;
    channels_ = numChannels;
    ringSize_ = maxLatency + maxBlock + 1;
    ring_.assign(static_cast<size_t>(numChannels), std::vector<float>(static_cast<size_t>(ringSize_), 0.0f));
    dry_.assign(static_cast<size_t>(numChannels), std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    bypassMix_.prepare(sampleRate, 0.020);
    deltaMix_.prepare(sampleRate, 0.020);
    matchGain_.prepare(sampleRate, 0.050);
    msCoeff_ = std::exp(-1.0 / (0.4 * sampleRate)); // ~400 ms loudness integration
    reset();
}

void OutputStage::reset() noexcept {
    for (auto& r : ring_) std::fill(r.begin(), r.end(), 0.0f);
    writePos_ = 0;
    fadeLen_ = fadePos_ = 0;
    msIn_ = msOut_ = 0.0;
    matchGain_.setImmediate(1.0f);
}

void OutputStage::snapTo(bool bypass, bool delta) noexcept {
    bypassMix_.setImmediate(bypass ? 1.0f : 0.0f);
    deltaMix_.setImmediate(delta ? 1.0f : 0.0f);
}

void OutputStage::setLatency(int samples, int fadeSamples) noexcept {
    const int next = std::clamp(samples, 0, ringSize_ - maxBlock_ - 1);
    if (fadeSamples > 0 && next != latency_) {
        fadeFrom_ = latency_;
        fadeLen_ = fadeSamples;
        fadePos_ = 0;
    } else {
        fadeLen_ = 0;
    }
    latency_ = next;
}

void OutputStage::captureDry(const float* const* in, int numChannels, int n) noexcept {
    const int chs = std::min(numChannels, channels_);
    const bool fading = fadeLen_ > 0;
    for (int c = 0; c < chs; ++c) {
        auto& ring = ring_[static_cast<size_t>(c)];
        auto& dry = dry_[static_cast<size_t>(c)];
        int w = writePos_;
        int r = (writePos_ - latency_ + ringSize_) % ringSize_;
        int rOld = (writePos_ - fadeFrom_ + ringSize_) % ringSize_;
        for (int i = 0; i < n; ++i) {
            ring[static_cast<size_t>(w)] = in[c][i];
            float v = ring[static_cast<size_t>(r)];
            if (fading) {
                const int k = fadePos_ + i;
                if (k < fadeLen_) {
                    const float a = static_cast<float>(k + 1) / static_cast<float>(fadeLen_);
                    const float old = ring[static_cast<size_t>(rOld)];
                    v = old + a * (v - old);
                }
            }
            dry[static_cast<size_t>(i)] = v;
            if (++w == ringSize_) w = 0;
            if (++r == ringSize_) r = 0;
            if (++rOld == ringSize_) rOld = 0;
        }
    }
    writePos_ = (writePos_ + n) % ringSize_;
    if (fading) {
        fadePos_ += n;
        if (fadePos_ >= fadeLen_) fadeLen_ = fadePos_ = 0;
    }
}

float OutputStage::matchGainDb() const noexcept { return gainToDb(matchGain_.current()); }

void OutputStage::finish(float* const* io, int numChannels, int n, bool bypass, bool delta, bool loudnessMatch) noexcept {
    const int chs = std::min(numChannels, channels_);

    // Loudness tracking: mean square summed per channel (energy), dry vs wet.
    // Per-channel energy, not the channel sum, so pure side content (L = -R)
    // is measured too (NR-H2).
    if (loudnessMatch) {
        for (int i = 0; i < n; ++i) {
            double eIn = 0.0, eOut = 0.0;
            for (int c = 0; c < chs; ++c) {
                const double d = dry_[static_cast<size_t>(c)][static_cast<size_t>(i)], w = io[c][i];
                eIn += d * d; eOut += w * w;
            }
            msIn_ = msCoeff_ * msIn_ + (1.0 - msCoeff_) * eIn;
            msOut_ = msCoeff_ * msOut_ + (1.0 - msCoeff_) * eOut;
        }
        float g = 1.0f;
        if (msOut_ > 1e-12 && msIn_ > 1e-12)
            g = static_cast<float>(std::clamp(std::sqrt(msIn_ / msOut_), 0.063, 15.85)); // ±24 dB
        matchGain_.setTarget(g);
    } else {
        matchGain_.setTarget(1.0f);
    }

    bypassMix_.setTarget(bypass ? 1.0f : 0.0f);
    deltaMix_.setTarget(delta ? 1.0f : 0.0f);

    for (int i = 0; i < n; ++i) {
        const float bm = bypassMix_.next();
        const float dm = deltaMix_.next();
        const float mg = matchGain_.next();
        for (int c = 0; c < chs; ++c) {
            const float dry = dry_[static_cast<size_t>(c)][static_cast<size_t>(i)];
            float wet = io[c][i] * mg;
            wet = wet - dm * dry;                       // delta: hear only the change
            // PDC-safe crossfaded bypass; fully bypassed is bit-exact dry.
            io[c][i] = bm >= 1.0f ? dry : sanitize(bm <= 0.0f ? wet : wet + bm * (dry - wet));
        }
    }
}

} // namespace nightrig
