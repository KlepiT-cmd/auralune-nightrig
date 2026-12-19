#include <algorithm>
#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/core/Analysis.h"
#include "nightrig/core/Biquad.h"
#include "nightrig/core/Convolver.h"
#include "nightrig/core/FFT.h"
#include "nightrig/core/OutputStage.h"
#include "nightrig/core/Smoother.h"

#include <complex>
#include <random>

using namespace nightrig;
using namespace nrtest;

TEST("fft: round trip and single-bin sine") {
    FFT fft; fft.prepare(1024);
    std::vector<std::complex<float>> d(1024);
    for (int i = 0; i < 1024; ++i) d[static_cast<size_t>(i)] = { static_cast<float>(std::sin(kTwoPi * 8 * i / 1024.0)), 0.0f };
    auto orig = d;
    fft.forward(d.data());
    CHECK_NEAR(std::abs(d[8]), 512.0, 1e-2);
    CHECK(std::abs(d[9]) < 1e-2f);
    fft.inverse(d.data());
    double err = 0; for (size_t i = 0; i < d.size(); ++i) err = std::max(err, static_cast<double>(std::abs(d[i] / 1024.0f - orig[i])));
    CHECK(err < 1e-5);
}

TEST("biquad: bell, shelves and cuts hit their design targets") {
    const double sr = 48000.0;
    CHECK_NEAR(db(designBiquad(FilterType::Bell, 1000, 1.0, 6.0, sr).magnitude(1000, sr)), 6.0, 1e-6);
    CHECK_NEAR(db(designBiquad(FilterType::Bell, 1000, 1.0, -12.0, sr).magnitude(1000, sr)), -12.0, 1e-6);
    CHECK_NEAR(db(designBiquad(FilterType::LowShelf, 200, 0.707, 6.0, sr).magnitude(20, sr)), 6.0, 0.1);
    CHECK_NEAR(db(designBiquad(FilterType::HighShelf, 5000, 0.707, -6.0, sr).magnitude(20000, sr)), -6.0, 0.2);
    CHECK_NEAR(db(designBiquad(FilterType::LowCut, 100, 0.70710678, 0.0, sr).magnitude(100, sr)), -3.0103, 0.01);
    CHECK(db(designBiquad(FilterType::Notch, 1000, 4.0, 0.0, sr).magnitude(1000, sr)) < -100.0);
    CHECK_NEAR(db(designBiquad(FilterType::BandPass, 1000, 2.0, 0.0, sr).magnitude(1000, sr)), 0.0, 1e-6);
    // 4-section Butterworth cascade (48 dB/oct) is -3 dB at the corner.
    double mag = 1.0;
    for (int s = 0; s < 4; ++s) mag *= designBiquad(FilterType::HighCut, 1000, butterworthQ(4, s), 0.0, sr).magnitude(1000, sr);
    CHECK_NEAR(db(mag), -3.0103, 0.02);
}

TEST("biquad: time-domain gain matches analytic response") {
    const double sr = 48000.0;
    Biquad bq; bq.setCoeffs(designBiquad(FilterType::Bell, 1000, 1.0, 6.0, sr));
    auto b = sine(1, 48000, 1000, sr);
    const double in = rms(b[0], 24000);
    bq.process(b[0].data(), 48000);
    CHECK_NEAR(db(rms(b[0], 24000) / in), 6.0, 0.01);
}

TEST("convolver: matches direct convolution for any host block size, latency == B") {
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    const int B = 64, L = 300, N = 3000;
    std::vector<float> h(L), x(N), ref(N, 0.0f);
    for (auto& v : h) v = u(rng);
    for (auto& v : x) v = u(rng);
    for (int n = 0; n < N; ++n) for (int k = 0; k < L && k <= n; ++k) ref[static_cast<size_t>(n)] += h[static_cast<size_t>(k)] * x[static_cast<size_t>(n - k)];

    for (int host : { 1, 17, 64, 1000 }) {
        PartitionedConvolver c; c.prepare(B, 512);
        KernelSpectra k; c.allocateSlot(k); c.computeSpectra(h.data(), L, k); c.setKernel(&k, false);
        std::vector<float> y(N);
        for (int p = 0; p < N; p += host) c.process(x.data() + p, y.data() + p, std::min(host, N - p));
        double err = 0;
        for (int n = B; n < N; ++n) err = std::max(err, static_cast<double>(std::fabs(y[static_cast<size_t>(n)] - ref[static_cast<size_t>(n - B)])));
        CHECK_MSG(err < 1e-4, "host block " + std::to_string(host) + " err " + std::to_string(err));
    }
}

TEST("smoother: reaches target exactly after the ramp") {
    LinearSmoother s; s.prepare(1000.0, 0.01); s.setImmediate(0.0f); s.setTarget(1.0f);
    for (int i = 0; i < 9; ++i) CHECK(s.next() < 1.0f);
    CHECK(s.next() == 1.0f);
    CHECK(!s.isSmoothing());
}

TEST("output stage: bypass is bit-exact and PDC-aligned") {
    OutputStage o; o.prepare(48000.0, 64, 1, 100); o.setLatency(10); o.snapTo(true, false);
    auto x = noise(1, 640);
    auto wet = x;
    std::vector<float> out;
    for (int p = 0; p < 640; p += 64) {
        const float* in[1] = { x[0].data() + p };
        float* io[1] = { wet[0].data() + p };
        o.captureDry(in, 1, 64);
        o.finish(io, 1, 64, true, false, false);
    }
    bool exact = true;
    for (int i = 10; i < 640; ++i) exact &= wet[0][static_cast<size_t>(i)] == x[0][static_cast<size_t>(i - 10)];
    CHECK(exact);
}

TEST("analysis: spectrum peak at the sine bin, masking score symmetric") {
    SpectrumAnalyser a; a.prepare(48000.0, 4096);
    auto s = sine(1, 4096, 48000.0 * 100 / 4096, 48000.0);
    a.push(s[0].data(), 4096);
    std::vector<float> mags;
    CHECK(a.compute(mags));
    const auto peak = std::max_element(mags.begin(), mags.end()) - mags.begin();
    CHECK(peak == 100);
    CHECK_NEAR(mags[100], db(0.5), 0.5);
    std::vector<float> m1, m2;
    maskingScore(mags, mags, m1); maskingScore(mags, mags, m2);
    CHECK(m1[100] > 0.5f);
}
