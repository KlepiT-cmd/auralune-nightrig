#pragma once
#include <complex>
#include <vector>

namespace nightrig {

/** Iterative radix-2 complex FFT. prepare() allocates (call off the audio
    thread); forward()/inverse() are allocation-free and real-time safe.
    inverse() is unscaled: inverse(forward(x)) == N * x. */
class FFT {
public:
    void prepare(int size);
    int size() const noexcept { return n_; }
    void forward(std::complex<float>* data) const noexcept;
    void inverse(std::complex<float>* data) const noexcept;
private:
    void transform(std::complex<float>* data) const noexcept;
    int n_ = 0;
    std::vector<int> rev_;
    std::vector<std::complex<float>> twiddle_;
};

} // namespace nightrig
