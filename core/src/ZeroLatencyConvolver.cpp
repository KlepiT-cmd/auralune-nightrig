#include "nightrig/core/ZeroLatencyConvolver.h"
#include <algorithm>
#include <cmath>

namespace nightrig {

void ZeroLatencyConvolver::prepare(int blockSize, int maxKernelLength) {
    B_ = blockSize;
    tail_.prepare(B_, std::max(B_, maxKernelLength - B_));
    history_.assign(static_cast<size_t>(2 * B_), 0.0f);
    tailOut_.assign(static_cast<size_t>(B_), 0.0f);
    current_ = previous_ = nullptr;
    reset();
}

void ZeroLatencyConvolver::reset() noexcept {
    std::fill(history_.begin(), history_.end(), 0.0f);
    tail_.reset();
    pos_ = line_ = 0;
    previous_ = nullptr;
    fadeRunning_ = false;
}

void ZeroLatencyConvolver::allocateSlot(SplitKernel& slot) const {
    slot.head.assign(static_cast<size_t>(B_), 0.0f);
    tail_.allocateSlot(slot.tail);
}

void ZeroLatencyConvolver::computeKernel(const float* ir, int length, SplitKernel& slot) const noexcept {
    for (int i = 0; i < B_; ++i) slot.head[static_cast<size_t>(B_ - 1 - i)] = i < length ? ir[i] : 0.0f;
    tail_.computeSpectra(ir + std::min(B_, length), std::max(0, length - B_), slot.tail);
}

void ZeroLatencyConvolver::setKernel(const SplitKernel* k, bool crossfade) noexcept {
    if (k == current_) return;
    previous_ = crossfade ? current_ : nullptr;
    current_ = k;
    fadeRunning_ = false; // the head fade starts at the next block edge, together with the tail
    tail_.setKernel(k ? &k->tail : nullptr, crossfade);
}

void ZeroLatencyConvolver::process(const float* in, float* out, int n) noexcept {
    auto fir = [this](const SplitKernel* k) {
        if (k == nullptr) return 0.0f;
        const float *h = k->head.data(), *x = history_.data() + line_;
        // Fixed lanes: vectorises without -ffast-math and sums in the same order everywhere.
        float acc[8] = {};
        for (int i = 0; i < B_; i += 8) for (int l = 0; l < 8; ++l) acc[l] += h[i + l] * x[i + l];
        return ((acc[0] + acc[1]) + (acc[2] + acc[3])) + ((acc[4] + acc[5]) + (acc[6] + acc[7]));
    };
    for (int done = 0; done < n;) {
        const int len = std::min(n - done, B_ - pos_);
        tail_.process(in + done, tailOut_.data(), len);
        for (int i = 0; i < len; ++i) {
            history_[static_cast<size_t>(line_)] = history_[static_cast<size_t>(line_ + B_)] = in[done + i];
            if (++line_ == B_) line_ = 0;
            float y;
            if (previous_ == nullptr) y = fir(current_);
            else if (!fadeRunning_) y = fir(previous_);
            else {
                const float t = (static_cast<float>(pos_ + i) + 0.5f) / static_cast<float>(B_);
                const float g = 0.5f - 0.5f * std::cos(3.14159265f * t);
                y = g * fir(current_) + (1.0f - g) * fir(previous_);
            }
            out[done + i] = y + tailOut_[static_cast<size_t>(i)];
        }
        done += len;
        pos_ += len;
        if (pos_ == B_) {
            pos_ = 0;
            if (fadeRunning_) { fadeRunning_ = false; previous_ = nullptr; }
            else if (previous_ != nullptr) fadeRunning_ = true;
        }
    }
}

} // namespace nightrig
