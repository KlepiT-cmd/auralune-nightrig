#include "nightrig/core/Analysis.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig {

void SpectrumAnalyser::prepare(double sampleRate, int fftSize) {
    sr_ = sampleRate;
    size_ = fftSize;
    ring_.assign(static_cast<size_t>(fftSize), 0.0f);
    writeIndex_.store(0);
    lastRead_ = 0;
    fft_.prepare(fftSize);
    work_.assign(static_cast<size_t>(fftSize), {});
    window_.resize(static_cast<size_t>(fftSize));
    for (int i = 0; i < fftSize; ++i)
        window_[static_cast<size_t>(i)] = static_cast<float>(0.5 - 0.5 * std::cos(kTwoPi * i / fftSize));
    smoothed_.assign(static_cast<size_t>(fftSize / 2 + 1), -120.0f);
}

void SpectrumAnalyser::push(const float* data, int n) noexcept {
    if (size_ == 0) return;
    uint32_t w = writeIndex_.load(std::memory_order_relaxed);
    const auto mask = static_cast<uint32_t>(size_ - 1);
    for (int i = 0; i < n; ++i) ring_[(w++) & mask] = data[i];
    writeIndex_.store(w, std::memory_order_release);
}

bool SpectrumAnalyser::compute(std::vector<float>& magnitudesDb) {
    const uint32_t w = writeIndex_.load(std::memory_order_acquire);
    if (w == lastRead_) return false;
    lastRead_ = w;
    const auto mask = static_cast<uint32_t>(size_ - 1);
    // Torn reads are possible but harmless for display purposes (no locks on the audio thread).
    for (int i = 0; i < size_; ++i)
        work_[static_cast<size_t>(i)] = { ring_[(w + static_cast<uint32_t>(i)) & mask] * window_[static_cast<size_t>(i)], 0.0f };
    fft_.forward(work_.data());
    const int bins = numBins();
    magnitudesDb.resize(static_cast<size_t>(bins));
    const float norm = 2.0f / (0.5f * static_cast<float>(size_)); // Hann coherent gain 0.5
    for (int b = 0; b < bins; ++b) {
        const float db = gainToDb(std::abs(work_[static_cast<size_t>(b)]) * norm, -120.0f);
        float& s = smoothed_[static_cast<size_t>(b)];
        s = db > s ? db : 0.8f * s + 0.2f * db; // fast attack, slow fall
        magnitudesDb[static_cast<size_t>(b)] = s;
    }
    return true;
}

void maskingScore(const std::vector<float>& aDb, const std::vector<float>& bDb, std::vector<float>& out, float floorDb) {
    const size_t n = std::min(aDb.size(), bDb.size());
    out.assign(n, 0.0f);
    for (size_t i = 0; i < n; ++i) {
        const float a = aDb[i], b = bDb[i];
        if (a <= floorDb || b <= floorDb) continue;
        const float loud = std::min(a, b) - floorDb;               // both must be present
        const float closeness = 1.0f - std::min(1.0f, std::fabs(a - b) / 12.0f);
        out[i] = std::clamp(loud / -floorDb, 0.0f, 1.0f) * closeness;
    }
}

void toLogBands(const std::vector<float>& perBin, double sampleRate, int numBands, std::vector<float>& out) {
    out.assign(static_cast<size_t>(numBands), 0.0f);
    if (perBin.size() < 2) return;
    const double nyq = sampleRate * 0.5, lo = 20.0;
    const double binHz = nyq / static_cast<double>(perBin.size() - 1);
    for (int b = 0; b < numBands; ++b) {
        const double f0 = lo * std::pow(nyq / lo, static_cast<double>(b) / numBands);
        const double f1 = lo * std::pow(nyq / lo, static_cast<double>(b + 1) / numBands);
        const auto i0 = static_cast<size_t>(f0 / binHz);
        const auto i1 = std::min(perBin.size() - 1, std::max(i0, static_cast<size_t>(f1 / binHz)));
        float m = 0.0f;
        for (size_t i = i0; i <= i1; ++i) m = std::max(m, perBin[i]);
        out[static_cast<size_t>(b)] = m;
    }
}

} // namespace nightrig
