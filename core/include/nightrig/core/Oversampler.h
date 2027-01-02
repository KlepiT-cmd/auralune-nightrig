#pragma once
#include "Platform.h"
#include <array>
#include <vector>

namespace nightrig {

/** Base-rate multiple for a quality mode; lower at high sample rates. */
int oversamplingFactor(QualityMode q, double sampleRate) noexcept;

/** Mono 2x/4x/8x/16x oversampler: cascaded linear-phase half-band FIRs.
    The round trip delay is padded to a whole number of base-rate samples and
    reported exactly by latencySamples(). prepare() allocates for all factors;
    everything else is real-time safe. */
class Oversampler {
public:
    static constexpr int kMaxStages = 4;
    void prepare(int maxBlock);
    void setFactor(int factor) noexcept;   // 2, 4, 8 or 16; clears the filters
    void reset() noexcept;
    int factor() const noexcept { return 1 << stages_; }
    int latencySamples() const noexcept { return latency_; }
    static int latencyForFactor(int factor) noexcept;

    double* upsample(const double* in, int n) noexcept;  // returns n * factor() samples, editable
    void downsample(double* out, int n) noexcept;        // consumes the upsampled buffer

private:
    struct HalfBand {
        std::vector<double> taps;       // the non-zero side taps, one side
        std::vector<double> up, down;   // mirrored delay lines
        int upPos = 0, downPos = 0;
        void prepare(int length);
        void reset() noexcept;
        void upsample(const double* in, double* out, int n) noexcept;
        void downsample(const double* in, double* out, int n) noexcept;
    };
    std::array<HalfBand, kMaxStages> bands_;
    std::array<std::vector<double>, kMaxStages> buffers_;
    std::array<double, 32> pad_{};
    int stages_ = 1, latency_ = 0, padLength_ = 0, padPos_ = 0;
};

} // namespace nightrig
