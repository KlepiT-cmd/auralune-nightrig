// The cabinet of an amplifier plugin: designs impulse responses on a background thread,
// hands them over lock-free and convolves. Shared by Nightrig Amp and Nightrig Bass.
#pragma once
#include "CabModel.h"
#include "nightrig/core/ZeroLatencyConvolver.h"
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

namespace nightrig::amp {

constexpr int kCabBlock = 128;

/** A plugin whose cabinet can play the user's own impulse response. */
class UserIrHost {
public:
    virtual ~UserIrHost() = default;
    static constexpr double kMinIrRate = 8000.0, kMaxIrRate = 384000.0, kMaxIrSeconds = 2.0;
    static constexpr int kMaxIrChannels = 8;
    /** Non-RT: provide the impulse response used by the "User IR" cabinet; empty removes it.
        False for a silent one or an impossible sample rate: the current one stays. */
    virtual bool setUserIr(std::vector<float> samples, double sampleRate) = 0;
    /** Value of the parameter "cab.type" that selects it. */
    virtual int userCabChoice() const noexcept = 0;
    /** The channel of an impulse response file to use. Not the sum: spaced microphones would cancel. */
    static int loudestChannel(const float* const* ch, int numChannels, int n) noexcept;
};

class CabStage {
public:
    /** weightFromHz: see CabSpec, used for user IRs. */
    explicit CabStage(double weightFromHz = 90.0) noexcept : weightFromHz_(weightFromHz) {}
    void prepare(double sampleRate, int channels);
    void reset() noexcept { for (auto& c : conv_) c.reset(); }
    bool setUserIr(std::vector<float> samples, double sampleRate); // see UserIrHost
    bool hasUserIr() const;
    /** Non-RT. id identifies the cabinet; user = play the user IR instead. True if a new response was made. */
    bool update(int id, const CabSpec& spec, bool user, const MicSetup& mic);
    /** RT: pick up a finished response; it fades in. */
    void consume() noexcept;
    void process(int channel, const float* in, float* out, int n) noexcept { conv_[static_cast<size_t>(channel)].process(in, out, n); }
private:
    // Three kernel sets handed over lock-free (active / fading / free).
    double weightFromHz_;
    int channels_ = 0;
    std::array<ZeroLatencyConvolver, 2> conv_;
    std::array<std::array<SplitKernel, 2>, 3> slots_;
    std::atomic<int> pendingSet_{ -1 }, activeSet_{ -1 }, prevSet_{ -1 };
    CabDesigner designer_;
    std::vector<float> ir_;
    std::array<double, 6> designed_{};
    bool designValid_ = false;
    mutable std::mutex userMutex_;       // non-RT threads only
    std::vector<float> userIr_;
    double userRate_ = 0.0;
    std::atomic<uint32_t> userRevision_{ 0 };
};

} // namespace nightrig::amp
