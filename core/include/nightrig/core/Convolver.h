#pragma once
#include "FFT.h"
#include <atomic>
#include <complex>
#include <vector>

namespace nightrig {

/** Frequency-domain partitions of an FIR kernel, prepared off the audio thread. */
struct KernelSpectra {
    std::vector<std::complex<float>> parts; // numParts * (2B) bins
    int numParts = 0;
    int kernelLength = 0;
};

/** Uniformly partitioned overlap-save convolver.
    - Latency: exactly blockSize() samples (internal framing).
    - Kernel swaps crossfade over one frame (click-free).
    - prepare()/designKernel() allocate; process()/setKernel() do not. */
class PartitionedConvolver {
public:
    void prepare(int blockSize, int maxKernelLength);
    void reset() noexcept;
    int blockSize() const noexcept { return B_; }

    /** Allocate a spectra slot big enough for maxKernelLength (non-RT). */
    void allocateSlot(KernelSpectra& slot) const;
    /** Transform a time-domain kernel into an allocated slot (non-RT, no allocation). */
    void computeSpectra(const float* kernel, int length, KernelSpectra& slot) const noexcept;

    /** RT: switch to a new kernel. If crossfade is false the switch is immediate. */
    void setKernel(const KernelSpectra* k, bool crossfade) noexcept;
    const KernelSpectra* kernel() const noexcept { return current_; }
    bool isCrossfading() const noexcept { return previous_ != nullptr; }

    /** RT: streaming process, any block size. In-place allowed. */
    void process(const float* in, float* out, int n) noexcept;

private:
    void runFrame() noexcept;
    void accumulate(const KernelSpectra& k, std::complex<float>* acc) noexcept;

    int B_ = 0, N_ = 0, maxParts_ = 0;
    FFT fft_;
    std::vector<float> inFrame_;               // 2B time samples
    std::vector<float> inFifo_, outFifo_;      // B each
    std::vector<std::complex<float>> fdl_;     // maxParts * N
    std::vector<std::complex<float>> work_, acc_, accPrev_;
    int fdlPos_ = 0, fifoPos_ = 0;
    const KernelSpectra* current_ = nullptr;
    const KernelSpectra* previous_ = nullptr;
};

} // namespace nightrig
