#pragma once
#include "FFT.h"
#include <atomic>
#include <complex>
#include <vector>

namespace nightrig {

/** Spectrum analyser. The audio thread push()es samples into a lock-free
    single-producer/single-consumer ring; the UI thread calls compute(). */
class SpectrumAnalyser {
public:
    void prepare(double sampleRate, int fftSize = 4096);
    void push(const float* data, int n) noexcept;              // audio thread
    /** UI thread: returns true if new data; fills magnitudesDb (fftSize/2+1 bins). */
    bool compute(std::vector<float>& magnitudesDb);
    double binFrequency(int bin) const noexcept { return bin * sr_ / static_cast<double>(size_); }
    int numBins() const noexcept { return size_ / 2 + 1; }
private:
    double sr_ = 48000.0;
    int size_ = 0;
    std::vector<float> ring_;
    std::atomic<uint32_t> writeIndex_{0};
    uint32_t lastRead_ = 0;
    FFT fft_;
    std::vector<std::complex<float>> work_;
    std::vector<float> window_;
    std::vector<float> smoothed_;
};

/** Masking/collision hint between two spectra (CLAUDE.md §5). Returns a
    per-bin score in [0,1]: high where both signals are loud and close in level. */
void maskingScore(const std::vector<float>& aDb, const std::vector<float>& bDb, std::vector<float>& out,
                  float floorDb = -60.0f);

/** Collapse a per-bin score to `numBands` log-spaced bands between 20 Hz and fs/2. */
void toLogBands(const std::vector<float>& perBin, double sampleRate, int numBands, std::vector<float>& out);

} // namespace nightrig
