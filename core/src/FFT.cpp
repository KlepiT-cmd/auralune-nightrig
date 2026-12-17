#include "nightrig/core/FFT.h"
#include "nightrig/core/Platform.h"
#include <cassert>
#include <utility>

namespace nightrig {

void FFT::prepare(int size) {
    assert(size >= 2 && (size & (size - 1)) == 0);
    n_ = size;
    rev_.assign(static_cast<size_t>(n_), 0);
    int bits = 0;
    while ((1 << bits) < n_) ++bits;
    for (int i = 0; i < n_; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev_[static_cast<size_t>(i)] = r;
    }
    twiddle_.resize(static_cast<size_t>(n_ / 2));
    for (int k = 0; k < n_ / 2; ++k) {
        const double a = -kTwoPi * k / n_;
        twiddle_[static_cast<size_t>(k)] = { static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a)) };
    }
}

void FFT::transform(std::complex<float>* d) const noexcept {
    for (int i = 0; i < n_; ++i) {
        const int r = rev_[static_cast<size_t>(i)];
        if (r > i) std::swap(d[i], d[r]);
    }
    for (int len = 2; len <= n_; len <<= 1) {
        const int half = len >> 1, step = n_ / len;
        for (int i = 0; i < n_; i += len) {
            for (int k = 0; k < half; ++k) {
                const std::complex<float> t = twiddle_[static_cast<size_t>(k * step)] * d[i + k + half];
                d[i + k + half] = d[i + k] - t;
                d[i + k] += t;
            }
        }
    }
}

void FFT::forward(std::complex<float>* d) const noexcept { transform(d); }

void FFT::inverse(std::complex<float>* d) const noexcept {
    for (int i = 0; i < n_; ++i) d[i] = std::conj(d[i]);
    transform(d);
    for (int i = 0; i < n_; ++i) d[i] = std::conj(d[i]);
}

} // namespace nightrig
