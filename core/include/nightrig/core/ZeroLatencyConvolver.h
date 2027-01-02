#pragma once
#include "Convolver.h"
#include <vector>

namespace nightrig {

/** Impulse response split into a direct FIR head and FFT partitions. */
struct SplitKernel {
    std::vector<float> head;   // first blockSize() taps, reversed
    KernelSpectra tail;        // the rest
};

/** Convolver without added latency: the first block of the impulse response
    runs as a direct FIR, the rest in a PartitionedConvolver whose one-block
    delay lines up with it. Kernel changes crossfade over one block. */
class ZeroLatencyConvolver {
public:
    void prepare(int blockSize, int maxKernelLength);
    void reset() noexcept;
    void allocateSlot(SplitKernel& slot) const;                                   // non-RT
    void computeKernel(const float* ir, int length, SplitKernel& slot) const noexcept; // non-RT, no allocation
    void setKernel(const SplitKernel* k, bool crossfade) noexcept;                // RT; call only when !isCrossfading()
    bool isCrossfading() const noexcept { return previous_ != nullptr; }
    const SplitKernel* kernel() const noexcept { return current_; }
    void process(const float* in, float* out, int n) noexcept;

private:
    int B_ = 0, pos_ = 0, line_ = 0;
    PartitionedConvolver tail_;
    std::vector<float> history_, tailOut_;
    const SplitKernel* current_ = nullptr;
    const SplitKernel* previous_ = nullptr;
    bool fadeRunning_ = false;
};

} // namespace nightrig
