#include "nightrig/core/Oversampler.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig {

int oversamplingFactor(QualityMode q, double sampleRate) noexcept {
    int f = q == QualityMode::Eco ? 4 : q == QualityMode::Ultra ? 16 : 8;
    for (double r = sampleRate; r > 50000.0 && f > 2; r *= 0.5) f /= 2;
    return f;
}

// Filter lengths (4m - 1). Later stages have a wider transition band.
static constexpr int kLengths[Oversampler::kMaxStages] = { 63, 23, 19, 15 };

static double besselI0(double x) noexcept {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
    return sum;
}

void Oversampler::HalfBand::prepare(int length) {
    const int half = (length - 1) / 2, count = (half + 1) / 2;
    const double beta = 10.06; // Kaiser window, about 100 dB stop band
    taps.assign(static_cast<size_t>(count), 0.0);
    double sum = 0.0;
    for (int i = 0; i < count; ++i) {
        const int n = 2 * i + 1;
        const double r = static_cast<double>(n) / (half + 1);
        const double w = besselI0(beta * std::sqrt(1.0 - r * r)) / besselI0(beta);
        taps[static_cast<size_t>(i)] = std::sin(0.5 * kPi * n) / (kPi * n) * w;
        sum += 2.0 * taps[static_cast<size_t>(i)];
    }
    for (auto& t : taps) t *= 0.5 / sum; // exact unity gain at DC
    // Double-length lines keep a contiguous window. up: one phase; down: full rate.
    up.assign(static_cast<size_t>(4 * count), 0.0);
    down.assign(static_cast<size_t>(2 * length), 0.0);
    reset();
}

void Oversampler::HalfBand::reset() noexcept {
    std::fill(up.begin(), up.end(), 0.0);
    std::fill(down.begin(), down.end(), 0.0);
    upPos = downPos = 0;
}

void Oversampler::HalfBand::upsample(const double* in, double* out, int n) noexcept {
    const int count = static_cast<int>(taps.size()), len = 2 * count;
    for (int i = 0; i < n; ++i) {
        up[static_cast<size_t>(upPos)] = up[static_cast<size_t>(upPos + len)] = in[i];
        if (++upPos == len) upPos = 0;
        const double* w = up.data() + upPos; // w[0] oldest ... w[len-1] newest
        double acc = 0.0;
        for (int k = 0; k < count; ++k) acc += taps[static_cast<size_t>(k)] * (w[count - 1 - k] + w[count + k]);
        out[2 * i] = 2.0 * acc;
        out[2 * i + 1] = w[count];
    }
}

void Oversampler::HalfBand::downsample(const double* in, double* out, int n) noexcept {
    const int count = static_cast<int>(taps.size()), len = 4 * count - 1, mid = 2 * count - 1;
    auto push = [&](double v) {
        down[static_cast<size_t>(downPos)] = down[static_cast<size_t>(downPos + len)] = v;
        if (++downPos == len) downPos = 0;
    };
    for (int i = 0; i < n; ++i) {
        push(in[2 * i]);
        const double* w = down.data() + downPos;
        double acc = 0.5 * w[mid];
        for (int k = 0; k < count; ++k) acc += taps[static_cast<size_t>(k)] * (w[mid - 2 * k - 1] + w[mid + 2 * k + 1]);
        out[i] = acc;
        push(in[2 * i + 1]);
    }
}

void Oversampler::prepare(int maxBlock) {
    for (int s = 0; s < kMaxStages; ++s) {
        bands_[static_cast<size_t>(s)].prepare(kLengths[s]);
        buffers_[static_cast<size_t>(s)].assign(static_cast<size_t>(maxBlock) << (s + 1), 0.0);
    }
    setFactor(factor());
}

static int roundTripAtTopRate(int stages) noexcept {
    int d = 0;
    for (int s = 0; s < stages; ++s) d += (kLengths[s] - 1) << (stages - 1 - s);
    return d;
}

int Oversampler::latencyForFactor(int factor) noexcept {
    int stages = 1;
    while (stages < kMaxStages && (1 << stages) < factor) ++stages;
    return (roundTripAtTopRate(stages) + (1 << stages) - 1) >> stages;
}

void Oversampler::setFactor(int factor) noexcept {
    stages_ = 1;
    while (stages_ < kMaxStages && (1 << stages_) < factor) ++stages_;
    latency_ = latencyForFactor(factor);
    padLength_ = (latency_ << stages_) - roundTripAtTopRate(stages_);
    reset();
}

void Oversampler::reset() noexcept {
    for (auto& b : bands_) b.reset();
    pad_.fill(0.0);
    padPos_ = 0;
}

double* Oversampler::upsample(const double* in, int n) noexcept {
    const double* src = in;
    for (int s = 0; s < stages_; ++s) {
        double* dst = buffers_[static_cast<size_t>(s)].data();
        bands_[static_cast<size_t>(s)].upsample(src, dst, n << s);
        src = dst;
    }
    double* top = buffers_[static_cast<size_t>(stages_ - 1)].data();
    if (padLength_ > 0)
        for (int i = 0; i < n << stages_; ++i) {
            std::swap(top[i], pad_[static_cast<size_t>(padPos_)]);
            if (++padPos_ == padLength_) padPos_ = 0;
        }
    return top;
}

void Oversampler::downsample(double* out, int n) noexcept {
    for (int s = stages_ - 1; s >= 0; --s) {
        double* dst = s > 0 ? buffers_[static_cast<size_t>(s - 1)].data() : out;
        bands_[static_cast<size_t>(s)].downsample(buffers_[static_cast<size_t>(s)].data(), dst, n << s);
    }
}

} // namespace nightrig
