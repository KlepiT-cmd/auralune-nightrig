// Second-order IIR sections. Coefficient formulas follow the public-domain
// "Audio EQ Cookbook" (R. Bristow-Johnson) — see docs/licences/README.md.
#pragma once
#include <complex>

namespace nightrig {

enum class FilterType : int { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass };

inline bool isGainType(FilterType t) noexcept {
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

struct BiquadCoeffs {
    // Normalised (a0 == 1). y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs identity() noexcept { return {}; }
    std::complex<double> response(double freqHz, double sampleRate) const noexcept;
    double magnitude(double freqHz, double sampleRate) const noexcept { return std::abs(response(freqHz, sampleRate)); }
};

/** Design one section. Frequency is clamped to (1 Hz, 0.49 * fs). */
BiquadCoeffs designBiquad(FilterType type, double freqHz, double q, double gainDb, double sampleRate) noexcept;

/** Butterworth Q for section k (0-based) of an order-2n cascade. */
double butterworthQ(int numSections, int sectionIndex) noexcept;

/** Transposed direct form II section with double-precision state. */
class Biquad {
public:
    void setCoeffs(const BiquadCoeffs& c) noexcept { c_ = c; }
    const BiquadCoeffs& coeffs() const noexcept { return c_; }
    void reset() noexcept { s1_ = s2_ = 0.0; }
    inline float process(float xin) noexcept {
        const double x = xin;
        const double y = c_.b0 * x + s1_;
        s1_ = c_.b1 * x - c_.a1 * y + s2_;
        s2_ = c_.b2 * x - c_.a2 * y;
        return static_cast<float>(y);
    }
    void process(float* data, int n) noexcept { for (int i = 0; i < n; ++i) data[i] = process(data[i]); }
private:
    BiquadCoeffs c_;
    double s1_ = 0.0, s2_ = 0.0;
};

} // namespace nightrig
