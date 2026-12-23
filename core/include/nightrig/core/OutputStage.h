#pragma once
#include "Smoother.h"
#include <vector>

namespace nightrig {

/** Shared end-of-chain stage used by every Nightrig module (CLAUDE.md §5):
      - PDC-safe bypass: the dry path is delayed by the module latency and the
        switch is a click-free crossfade.
      - Delta/listen mode: output = wet - delayed dry ("hear only the change").
      - Loudness-matched A/B: wet gain follows the input loudness so bypass
        comparisons are level-fair.
    Usage per block: captureDry() before processing, finish() after. */
class OutputStage {
public:
    void prepare(double sampleRate, int maxBlock, int numChannels, int maxLatency);
    void reset() noexcept;
    /** Jump bypass/delta to a state without a ramp (after prepare/reset/state load). */
    void snapTo(bool bypass, bool delta) noexcept;
    /** Set the dry-path delay. With fadeSamples > 0 the dry path crossfades
        linearly from the old delay to the new one over that many samples,
        starting with the next captureDry() (gain (k+1)/fadeSamples at sample k),
        so a latency change never jumps. */
    void setLatency(int samples, int fadeSamples = 0) noexcept;
    int latency() const noexcept { return latency_; }

    void captureDry(const float* const* in, int numChannels, int n) noexcept;
    void finish(float* const* io, int numChannels, int n, bool bypass, bool delta, bool loudnessMatch) noexcept;

    float matchGainDb() const noexcept; // for UI display

private:
    double sr_ = 48000.0;
    int maxBlock_ = 0, channels_ = 0, latency_ = 0, ringSize_ = 0, writePos_ = 0;
    int fadeFrom_ = 0, fadeLen_ = 0, fadePos_ = 0; // dry latency crossfade
    std::vector<std::vector<float>> ring_;   // dry delay lines
    std::vector<std::vector<float>> dry_;    // delayed dry for this block
    LinearSmoother bypassMix_, deltaMix_;
    LinearSmoother matchGain_;
    double msIn_ = 0.0, msOut_ = 0.0, msCoeff_ = 0.0;
};

} // namespace nightrig
