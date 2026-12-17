// Auralune Nightrig — shared DSP core
// Platform helpers: denormal handling, NaN/Inf guards, dB conversion.
#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>

#if defined(__SSE__) || defined(__x86_64__) || defined(_M_X64) || defined(_M_IX86_FP)
  #include <xmmintrin.h>
  #define NIGHTRIG_X86 1
#elif defined(__aarch64__) || defined(_M_ARM64)
  #define NIGHTRIG_ARM64 1
#endif

namespace nightrig {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

/** RAII guard that flushes denormals to zero on the current thread.
    Construct at the top of every audio callback (CLAUDE.md §6 Threading). */
class ScopedNoDenormals {
public:
    ScopedNoDenormals() noexcept {
#if NIGHTRIG_X86
        saved_ = _mm_getcsr();
        _mm_setcsr(static_cast<unsigned int>(saved_) | 0x8040u); // FTZ | DAZ
#elif NIGHTRIG_ARM64
        uint64_t fpcr;
        __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
        saved_ = fpcr;
        fpcr |= (1ull << 24); // FZ
        __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr));
#endif
    }
    ~ScopedNoDenormals() noexcept {
#if NIGHTRIG_X86
        _mm_setcsr(static_cast<unsigned int>(saved_ & 0xffffffffu));
#elif NIGHTRIG_ARM64
        __asm__ __volatile__("msr fpcr, %0" : : "r"(saved_));
#endif
    }
    ScopedNoDenormals(const ScopedNoDenormals&) = delete;
    ScopedNoDenormals& operator=(const ScopedNoDenormals&) = delete;
private:
    uint64_t saved_ = 0;
};

/** Replace NaN/Inf with 0 and clamp absurd values. Used at module boundaries. */
inline float sanitize(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    return std::clamp(x, -64.0f, 64.0f); // +36 dBFS hard safety ceiling
}

inline void sanitizeBuffer(float* data, int n) noexcept {
    for (int i = 0; i < n; ++i) data[i] = sanitize(data[i]);
}

inline float dbToGain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }
inline double dbToGain(double db) noexcept { return std::pow(10.0, db * 0.05); }

inline float gainToDb(float g, float floorDb = -150.0f) noexcept {
    return g > 0.0f ? std::max(floorDb, 20.0f * std::log10(g)) : floorDb;
}

/** Quality modes shared by all modules (CLAUDE.md §4.4). */
enum class QualityMode : int { Eco = 0, Normal = 1, Ultra = 2 };

} // namespace nightrig
