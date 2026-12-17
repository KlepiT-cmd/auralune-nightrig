#include "nightrig/core/Convolver.h"
#include <algorithm>
#include <cassert>

namespace nightrig {

void PartitionedConvolver::prepare(int blockSize, int maxKernelLength) {
    assert(blockSize > 0 && (blockSize & (blockSize - 1)) == 0);
    B_ = blockSize;
    N_ = 2 * B_;
    maxParts_ = std::max(1, (maxKernelLength + B_ - 1) / B_);
    fft_.prepare(N_);
    inFrame_.assign(static_cast<size_t>(N_), 0.0f);
    inFifo_.assign(static_cast<size_t>(B_), 0.0f);
    outFifo_.assign(static_cast<size_t>(B_), 0.0f);
    fdl_.assign(static_cast<size_t>(maxParts_ * N_), {});
    work_.assign(static_cast<size_t>(N_), {});
    acc_.assign(static_cast<size_t>(N_), {});
    accPrev_.assign(static_cast<size_t>(N_), {});
    current_ = previous_ = nullptr;
    reset();
}

void PartitionedConvolver::reset() noexcept {
    std::fill(inFrame_.begin(), inFrame_.end(), 0.0f);
    std::fill(inFifo_.begin(), inFifo_.end(), 0.0f);
    std::fill(outFifo_.begin(), outFifo_.end(), 0.0f);
    std::fill(fdl_.begin(), fdl_.end(), std::complex<float>{});
    fdlPos_ = 0;
    fifoPos_ = 0;
    previous_ = nullptr;
}

void PartitionedConvolver::allocateSlot(KernelSpectra& slot) const {
    slot.parts.assign(static_cast<size_t>(maxParts_ * N_), {});
    slot.numParts = 0;
    slot.kernelLength = 0;
}

void PartitionedConvolver::computeSpectra(const float* kernel, int length, KernelSpectra& slot) const noexcept {
    const int parts = std::min(maxParts_, (length + B_ - 1) / B_);
    for (int p = 0; p < parts; ++p) {
        std::complex<float>* dst = slot.parts.data() + static_cast<size_t>(p * N_);
        for (int i = 0; i < N_; ++i) {
            const int src = p * B_ + i;
            dst[i] = (i < B_ && src < length) ? std::complex<float>(kernel[src], 0.0f) : std::complex<float>{};
        }
        fft_.forward(dst);
    }
    slot.numParts = parts;
    slot.kernelLength = length;
}

void PartitionedConvolver::setKernel(const KernelSpectra* k, bool crossfade) noexcept {
    if (k == current_) return;
    previous_ = (crossfade && current_ != nullptr) ? current_ : nullptr;
    current_ = k;
}

void PartitionedConvolver::accumulate(const KernelSpectra& k, std::complex<float>* acc) noexcept {
    std::fill(acc, acc + N_, std::complex<float>{});
    for (int p = 0; p < k.numParts; ++p) {
        const int slot = (fdlPos_ - p + maxParts_) % maxParts_;
        const std::complex<float>* x = fdl_.data() + static_cast<size_t>(slot * N_);
        const std::complex<float>* h = k.parts.data() + static_cast<size_t>(p * N_);
        for (int i = 0; i < N_; ++i) acc[i] += x[i] * h[i];
    }
}

void PartitionedConvolver::runFrame() noexcept {
    // Slide the 2B input frame and append the newest B samples.
    std::copy(inFrame_.begin() + B_, inFrame_.end(), inFrame_.begin());
    std::copy(inFifo_.begin(), inFifo_.end(), inFrame_.begin() + B_);

    fdlPos_ = (fdlPos_ + 1) % maxParts_;
    std::complex<float>* x = fdl_.data() + static_cast<size_t>(fdlPos_ * N_);
    for (int i = 0; i < N_; ++i) x[i] = { inFrame_[static_cast<size_t>(i)], 0.0f };
    fft_.forward(x);

    const float scale = 1.0f / static_cast<float>(N_);
    if (current_ == nullptr) { std::fill(outFifo_.begin(), outFifo_.end(), 0.0f); return; }

    accumulate(*current_, acc_.data());
    fft_.inverse(acc_.data());
    if (previous_ != nullptr) {
        accumulate(*previous_, accPrev_.data());
        fft_.inverse(accPrev_.data());
        for (int i = 0; i < B_; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(B_);
            const float fadeIn = 0.5f - 0.5f * std::cos(3.14159265f * t);
            outFifo_[static_cast<size_t>(i)] = scale * (fadeIn * acc_[static_cast<size_t>(B_ + i)].real()
                                             + (1.0f - fadeIn) * accPrev_[static_cast<size_t>(B_ + i)].real());
        }
        previous_ = nullptr;
    } else {
        for (int i = 0; i < B_; ++i) outFifo_[static_cast<size_t>(i)] = scale * acc_[static_cast<size_t>(B_ + i)].real();
    }
}

void PartitionedConvolver::process(const float* in, float* out, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        const float x = in[i];
        out[i] = outFifo_[static_cast<size_t>(fifoPos_)];
        inFifo_[static_cast<size_t>(fifoPos_)] = x;
        if (++fifoPos_ == B_) { runFrame(); fifoPos_ = 0; }
    }
}

} // namespace nightrig
