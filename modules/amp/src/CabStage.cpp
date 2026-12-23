#include "nightrig/amp/CabStage.h"
#include "nightrig/core/Platform.h"
#include <algorithm>
#include <cmath>

namespace nightrig::amp {

void CabStage::prepare(double sampleRate, int channels) {
    channels_ = channels;
    int irLength = 4096; // 85 ms at 48 kHz
    while (irLength < 0.08 * sampleRate) irLength *= 2;
    designer_.prepare(sampleRate, irLength);
    for (auto& c : conv_) c.prepare(kCabBlock, irLength);
    for (auto& set : slots_) for (auto& s : set) conv_[0].allocateSlot(s);
    pendingSet_ = -1; activeSet_ = -1; prevSet_ = -1;
    designValid_ = false;
}

int UserIrHost::loudestChannel(const float* const* ch, int numChannels, int n) noexcept {
    int best = 0;
    double most = -1.0;
    for (int c = 0; c < numChannels; ++c) {
        double sum = 0.0;
        for (int i = 0; i < n; ++i) { const double v = sanitize(ch[c][i]); sum += v * v; }
        if (sum > most) { most = sum; best = c; }
    }
    return best;
}

bool CabStage::setUserIr(std::vector<float> samples, double sampleRate) {
    if (!samples.empty()) {
        if (!(sampleRate >= UserIrHost::kMinIrRate && sampleRate <= UserIrHost::kMaxIrRate)) return false;
        const double longest = UserIrHost::kMaxIrSeconds * sampleRate;
        if (static_cast<double>(samples.size()) > longest) samples.resize(static_cast<size_t>(longest));
        float peak = 0.0f;
        for (auto& v : samples) { v = sanitize(v); peak = std::max(peak, std::fabs(v)); } // float files may carry NaN or Inf
        if (peak < 1e-5f) return false; // silence would mute the amplifier
    }
    const std::lock_guard<std::mutex> lock(userMutex_);
    userIr_ = std::move(samples);
    userRate_ = sampleRate;
    userRevision_.fetch_add(1);
    return true;
}

bool CabStage::hasUserIr() const { const std::lock_guard<std::mutex> lock(userMutex_); return !userIr_.empty(); }

bool CabStage::update(int id, const CabSpec& spec, bool user, const MicSetup& mic) {
    if (pendingSet_.load(std::memory_order_acquire) != -1) return false; // not picked up yet
    const std::array<double, 6> want { user ? -1.0 : id, user ? 0.0 : mic.type, user ? 0.0 : mic.position,
                                       user ? 0.0 : mic.distance, user ? 0.0 : mic.room, user ? userRevision_.load() : 0.0 };
    if (designValid_ && want == designed_) return false;
    const int active = activeSet_.load(std::memory_order_acquire), prev = prevSet_.load(std::memory_order_acquire);
    int freeSet = 0;
    while (freeSet == active || freeSet == prev) ++freeSet;
    auto& set = slots_[static_cast<size_t>(freeSet)];
    if (user) {
        const std::lock_guard<std::mutex> lock(userMutex_);
        designer_.conform(userIr_, userRate_, ir_, weightFromHz_);
    } else {
        designer_.designDry(spec, mic);
    }
    for (int c = 0; c < channels_; ++c) {
        if (!user) designer_.addRoom(mic, c, ir_);
        conv_[0].computeKernel(ir_.data(), static_cast<int>(ir_.size()), set[static_cast<size_t>(c)]);
    }
    designed_ = want;
    designValid_ = true;
    pendingSet_.store(freeSet, std::memory_order_release);
    return true;
}

void CabStage::consume() noexcept {
    if (conv_[0].isCrossfading()) return;
    prevSet_.store(-1, std::memory_order_release);
    const int pending = pendingSet_.load(std::memory_order_acquire);
    if (pending == -1) return;
    const int active = activeSet_.load(std::memory_order_relaxed);
    prevSet_.store(active, std::memory_order_release);
    for (int c = 0; c < channels_; ++c)
        conv_[static_cast<size_t>(c)].setKernel(&slots_[static_cast<size_t>(pending)][static_cast<size_t>(c)], active != -1);
    activeSet_.store(pending, std::memory_order_release);
    pendingSet_.store(-1, std::memory_order_release);
}

} // namespace nightrig::amp
