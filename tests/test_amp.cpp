// Nightrig Amp and the circuit building blocks underneath it.
#include "TestFramework.h"
#include "TestUtil.h"
#include "GoldenUtil.h"
#include "nightrig/amp/HeadNames.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/core/Oversampler.h"
#include "nightrig/core/RcNetwork.h"
#include "nightrig/core/Waveshaper.h"
#include "nightrig/core/ZeroLatencyConvolver.h"

#include <algorithm>
#include <complex>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

using namespace nightrig;
using namespace nrtest;
using amp::NightrigAmp;

static constexpr double kRate = 48000.0;

/** Plucked-string test signal (fifths and octaves), peak -10 dBFS like a hot guitar input. */
static std::vector<float> guitar(double sr, double seconds) {
    std::vector<float> out(static_cast<size_t>(sr * seconds), 0.0f);
    const double roots[] = { 82.41, 110.0, 98.0, 130.81 };
    const auto step = static_cast<size_t>(sr * 0.5);
    uint32_t seed = 5;
    for (size_t e = 0; e * step < out.size(); ++e)
        for (double ratio : { 1.0, 1.4983, 2.0 }) {
            const auto period = static_cast<size_t>(sr / (roots[e % 4] * ratio));
            std::vector<double> line(period);
            double z = 0.0, mean = 0.0;
            for (auto& v : line) { seed = seed * 1664525u + 1013904223u; z += 0.06 * (static_cast<double>(seed >> 8) / 8388608.0 - 1.0 - z); v = z; mean += z; }
            for (auto& v : line) v -= mean / static_cast<double>(period);
            for (size_t i = 0; i < step && e * step + i < out.size(); ++i) {
                const size_t k = i % period;
                const double y = line[k];
                line[k] = 0.499 * (y + line[(k + 1) % period]);
                out[e * step + i] += static_cast<float>(y * std::min(1.0, static_cast<double>(step - i) / 1500.0));
            }
        }
    float peak = 0.0f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    for (auto& v : out) v *= 0.3f / peak;
    return out;
}

static void setHead(NightrigAmp& m, int head, int mode) {
    setParam(m, "amp.head", static_cast<float>(head)); setParam(m, "amp.mode", static_cast<float>(mode));
    for (int k = 0; k < amp::kNumKnobs; ++k) setParam(m, NightrigAmp::knobId(k), amp::headModels()[static_cast<size_t>(head)].defaults[static_cast<size_t>(k)]);
}
static bool allFinite(const Buffer& b, float limit) {
    for (auto& c : b) for (float v : c) if (!std::isfinite(v) || std::fabs(v) > limit) return false;
    return true;
}
static double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double d = 0.0, s = 0.0;
    for (size_t i = 0; i < a.size(); ++i) { d += std::pow(static_cast<double>(a[i]) - b[i], 2); s += std::pow(static_cast<double>(a[i]), 2); }
    return 10.0 * std::log10(d / std::max(s, 1e-30) + 1e-30);
}

// --- circuit building blocks -------------------------------------------------
TEST("circuit: tone stack netlist matches the published transfer function") {
    // D. Yeh, J. Smith, "Discretization of the '59 ... Tone Stack", DAFx 2006: symbolic third-order response.
    const double R1 = 250e3, R2 = 1e6, R3 = 25e3, R4 = 56e3, C1 = 250e-12, C2 = 20e-9, C3 = 20e-9, fs = 384000.0, c = C1 * C2 * C3;
    for (double t : { 0.1, 0.9 }) for (double l : { 0.1, 0.9 }) for (double m : { 0.2, 0.8 }) {
        RcNetwork n;
        n.resistor(1, 2, R4); n.capacitor(1, 3, C1); n.resistor(3, 4, R1 * (1 - t)); n.resistor(4, 5, R1 * t); n.capacitor(2, 5, C2);
        n.resistor(5, 6, R2 * l); n.resistor(6, 7, R3 * (1 - m)); n.resistor(7, 0, R3 * m); n.capacitor(2, 7, C3);
        REQUIRE(n.build(4, fs));
        const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
            + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3) + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
            + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3) + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double b3 = c * (l * m * (R1 * R2 * R3 + R2 * R3 * R4) + (m - m * m) * (R1 * R3 * R3 + R3 * R3 * R4) + t * (1 - m) * R1 * R3 * R4 + t * l * R1 * R2 * R4);
        const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3) + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
            - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3) + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
            + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        const double a3 = c * (l * m * (R1 * R2 * R3 + R2 * R3 * R4) + (m - m * m) * (R1 * R3 * R3 + R3 * R3 * R4) - m * R1 * R3 * R4 + l * R1 * R2 * R4 + R1 * R3 * R4);
        for (double f : { 100.0, 1000.0, 5000.0 }) {
            const std::complex<double> s(0.0, kTwoPi * f);
            const double want = db(std::abs((b1 * s + b2 * s * s + b3 * s * s * s) / (1.0 + a1 * s + a2 * s * s + a3 * s * s * s)));
            n.reset();
            double re = 0.0, im = 0.0;
            const int total = static_cast<int>(fs * 0.1);
            for (int i = 0; i < 2 * total; ++i) {
                const double y = n.process(std::sin(kTwoPi * f * i / fs));
                if (i >= total) { re += y * std::cos(kTwoPi * f * i / fs); im += y * std::sin(kTwoPi * f * i / fs); }
            }
            CHECK_NEAR(db(2.0 * std::hypot(re, im) / total), want, 0.05);
        }
    }
}

TEST("circuit: oversampler round trip is a pure delay of the reported latency") {
    for (int factor : { 2, 4, 8, 16 }) {
        Oversampler o; o.prepare(32); o.setFactor(factor);
        CHECK(o.latencySamples() == Oversampler::latencyForFactor(factor));
        std::vector<double> x(4096), y(4096);
        for (size_t i = 0; i < x.size(); ++i) x[i] = std::sin(kTwoPi * 1000.0 * static_cast<double>(i) / kRate);
        for (size_t i = 0; i < x.size(); i += 32) { o.upsample(&x[i], 32); o.downsample(&y[i], 32); }
        double err = 0.0;
        for (size_t i = 500; i < x.size(); ++i) err = std::max(err, std::fabs(y[i] - x[i - static_cast<size_t>(o.latencySamples())]));
        CHECK_MSG(err < 1e-4, "factor " + std::to_string(factor) + " err " + std::to_string(err));
    }
}

TEST("circuit: anti-aliased clipper follows its static curve") {
    AntialiasedClipper c;
    double worst = 0.0;
    for (int i = 0; i < 20000; ++i) {
        const double x = 5.0 * std::sin(kTwoPi * i / 10000.0);
        const double y = c.process(x, 1.8, 3.0);
        worst = std::max(worst, std::fabs(y - AntialiasedClipper::shape(x, 1.8, 3.0)));
    }
    CHECK_MSG(worst < 0.002, std::to_string(worst)); // half a sample of slope
}

TEST("circuit: zero-latency convolver equals direct convolution; kernel swap crossfades") {
    const auto noiseA = noise(1, 700, 3), noiseB = noise(1, 700, 4), x = noise(1, 6000, 5);
    for (int host : { 1, 37, 128, 1000 }) {
        ZeroLatencyConvolver z; z.prepare(64, 700);
        SplitKernel a, b; z.allocateSlot(a); z.allocateSlot(b);
        z.computeKernel(noiseA[0].data(), 700, a); z.computeKernel(noiseB[0].data(), 700, b);
        z.setKernel(&a, false);
        std::vector<float> y(6000);
        bool swapped = false;
        for (int p = 0; p < 6000; p += host) {
            if (!swapped && p >= 3000) { z.setKernel(&b, true); swapped = true; }
            z.process(x[0].data() + p, y.data() + p, std::min(host, 6000 - p));
        }
        CHECK(!z.isCrossfading());
        double err = 0.0;
        for (int i = 0; i < 6000; ++i) {
            if (i >= 3000 && i < 4200) continue; // fade region (host block + two frames)
            const auto& h = i < 3000 ? noiseA[0] : noiseB[0];
            double r = 0.0;
            for (int k = 0; k < 700 && k <= i; ++k) r += static_cast<double>(h[static_cast<size_t>(k)]) * x[0][static_cast<size_t>(i - k)];
            err = std::max(err, std::fabs(r - y[static_cast<size_t>(i)]));
        }
        CHECK_MSG(err < 1e-4, "host " + std::to_string(host) + " err " + std::to_string(err));
    }
}

// --- amplifier ---------------------------------------------------------------
TEST("amp: every head and channel plays at matched loudness and sounds different") {
    const auto di = guitar(kRate, 2.0);
    std::vector<std::vector<float>> renders;
    for (int h = 0; h < amp::kNumHeads; ++h)
        for (int md = 0; md < amp::headModels()[static_cast<size_t>(h)].numModes(); ++md) {
            NightrigAmp m; setHead(m, h, md); setParam(m, "cab.room", 0);
            m.prepare(kRate, 256, 2);
            Buffer b{ di, di };
            render(m, b, 256);
            const double level = db(rms(b[0]));
            const std::string name = std::string(amp::headModels()[static_cast<size_t>(h)].archetype) + "/" + std::to_string(md);
            CHECK_MSG(level > -22.0 && level < -18.0, name + " " + std::to_string(level) + " dBFS");
            CHECK_MSG(allFinite(b, 1.0f), name + " peaks above 0 dBFS at the default panel");
            CHECK(b[0] == b[1]); // no room: identical channels
            for (const auto& other : renders) CHECK_MSG(difference(b[0], other) > -20.0, name + " is a duplicate");
            renders.push_back(b[0]);
        }
}

TEST("amp: every labelled knob does something, hidden knobs do nothing") {
    const auto di = guitar(kRate, 0.5);
    for (int h = 0; h < amp::kNumHeads; ++h) {
        const auto& model = amp::headModels()[static_cast<size_t>(h)];
        auto play = [&](int knob, float value) {
            NightrigAmp m; setHead(m, h, model.startMode);
            if (knob >= 0) setParam(m, NightrigAmp::knobId(knob), value);
            m.prepare(kRate, 256, 1);
            Buffer b{ di }; render(m, b, 256); return b[0];
        };
        for (int k = 0; k < amp::kNumKnobs; ++k) {
            const auto low = play(k, 1.0f), high = play(k, 9.0f);
            const std::string name = std::string(model.archetype) + " knob " + std::to_string(k);
            if (model.labels[static_cast<size_t>(k)]) CHECK_MSG(difference(low, high) > -25.0, name);
            else CHECK_MSG(low == high, name);
        }
    }
}

TEST("amp: gain increases distortion, clean heads stay clean") {
    auto thd = [](int head, int mode, float gain, float level) {
        NightrigAmp m; setHead(m, head, mode); setParam(m, "amp.gain", gain); setParam(m, "amp.gain2", 0); setParam(m, "cab.on", 0);
        m.prepare(kRate, 256, 1);
        auto b = sine(1, 48000, 200, kRate, level);
        render(m, b, 256);
        double h[10] = {};
        for (int k = 1; k < 10; ++k) {
            double re = 0, im = 0;
            for (int i = 24000; i < 48000; ++i) { re += b[0][static_cast<size_t>(i)] * std::cos(kTwoPi * 200 * k * i / kRate); im += b[0][static_cast<size_t>(i)] * std::sin(kTwoPi * 200 * k * i / kRate); }
            h[k] = std::hypot(re, im);
        }
        double sum = 0; for (int k = 2; k < 10; ++k) sum += h[k] * h[k];
        return std::sqrt(sum) / h[1];
    };
    CHECK_MSG(thd(1, 0, 3, 0.1f) < 0.03, "clean 65: " + std::to_string(thd(1, 0, 3, 0.1f)));
    CHECK_MSG(thd(7, 0, 4, 0.1f) < 0.05, "boutique clean: " + std::to_string(thd(7, 0, 4, 0.1f)));
    CHECK(thd(5, 2, 7, 0.1f) > 0.2);
    CHECK(thd(6, 2, 7, 0.1f) > 0.2);
    for (int h = 0; h < amp::kNumHeads; ++h) CHECK_MSG(thd(h, 0, 8, 0.1f) > 1.5 * thd(h, 0, 2, 0.1f), std::to_string(h));
}

TEST("amp: aliasing stays inside the amplifier budget (docs/dsp/nightrig-amp.md)") {
    // Strongest non-harmonic component below 20 kHz, relative to the fundamental; -6 dBFS, default panel, no cabinet.
    const int N = 16384;
    FFT fft; fft.prepare(N);
    auto worst = [&](int head, int factor, double f0) {
        const int bin = static_cast<int>(f0 * N / kRate) | 1;
        amp::HeadEngine e; e.prepare(kRate, 32, factor);
        const auto& model = amp::headModels()[static_cast<size_t>(head)];
        e.select(head, model.startMode);
        amp::Panel p; for (size_t k = 0; k < p.knobs.size(); ++k) p.knobs[k] = model.defaults[k];
        std::vector<double> x(3 * static_cast<size_t>(N)), y(x.size());
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5 * std::sin(kTwoPi * static_cast<double>((static_cast<long long>(i) * bin) % N) / N);
        for (size_t i = 0; i < x.size(); i += 32) e.process(&x[i], &y[i], 32, p);
        std::vector<std::complex<float>> w(static_cast<size_t>(N));
        for (int i = 0; i < N; ++i) {
            const double t = kTwoPi * i / N;
            w[static_cast<size_t>(i)] = static_cast<float>(y[static_cast<size_t>(2 * N + i)] * (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t)));
        }
        fft.forward(w.data());
        double peak = 0.0;
        for (int b = 10; b < static_cast<int>(20000.0 * N / kRate); ++b) {
            int r = b % bin; r = std::min(r, bin - r);
            if (r > 4) peak = std::max(peak, static_cast<double>(std::abs(w[static_cast<size_t>(b)])));
        }
        return db(peak / static_cast<double>(std::abs(w[static_cast<size_t>(bin)])));
    };
    const int factors[] = { 4, 8, 16 };
    const double limit1k[] = { -55.0, -65.0, -80.0 }, limit5k[] = { -40.0, -48.0, -60.0 };
    for (int h = 0; h < amp::kNumHeads; ++h)
        for (int q = 0; q < 3; ++q) {
            const double a = worst(h, factors[q], 1000.0), b = worst(h, factors[q], 5000.0);
            CHECK_MSG(a < limit1k[q], "1 kHz head " + std::to_string(h) + " x" + std::to_string(factors[q]) + ": " + std::to_string(a));
            CHECK_MSG(b < limit5k[q], "5 kHz head " + std::to_string(h) + " x" + std::to_string(factors[q]) + ": " + std::to_string(b));
        }
}

TEST("amp: bypass is bit-exact and aligned, latency is reported per quality") {
    for (int q = 0; q < 3; ++q) {
        NightrigAmp m; setParam(m, "bypass", 1); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kRate, 128, 2);
        const int lat = m.latencySamples();
        CHECK(lat == Oversampler::latencyForFactor(q == 0 ? 4 : q == 1 ? 8 : 16));
        const auto x = noise(2, 4096); auto y = x;
        render(m, y, 128);
        bool exact = true;
        for (size_t i = static_cast<size_t>(lat); i < 4096; ++i) exact &= y[0][i] == x[0][i - static_cast<size_t>(lat)];
        CHECK(exact);
    }
}

TEST("amp: switching heads while playing fades instead of clicking") {
    NightrigAmp m; setHead(m, 1, 0); setParam(m, "cab.on", 0);
    m.prepare(kRate, 64, 1);
    auto b = sine(1, 48000, 110, kRate, 0.2f);
    double steady = 0.0, worst = 0.0;
    float last = 0.0f;
    for (int pos = 0; pos + 64 <= 48000; pos += 64) {
        if (pos == 24000 / 64 * 64) setHead(m, 7, 0); // clean to clean: a click would stand out
        float* p[1] = { b[0].data() + pos };
        ProcessContext ctx; ctx.channels = p; ctx.numChannels = 1; ctx.numSamples = 64;
        m.process(ctx);
        for (int i = 0; i < 64; ++i) {
            const double d = std::fabs(static_cast<double>(p[0][i]) - last); last = p[0][i];
            if (pos > 12000 && (pos < 23000 || pos > 36000)) steady = std::max(steady, d);
            else if (pos >= 23000) worst = std::max(worst, d);
        }
    }
    CHECK_MSG(worst < 2.0 * steady, std::to_string(worst) + " vs steady " + std::to_string(steady));
}

TEST("amp: Bright, channel, quality and input switches do not click") {
    struct Switch { const char* id; float from, to; int head; };
    for (const auto& sw : { Switch{ "amp.bright", 0, 1, 1 }, Switch{ "amp.bright", 1, 0, 1 }, Switch{ "amp.bright", 0, 1, 7 },
                            Switch{ "amp.mode", 1, 0, 6 }, Switch{ "quality", 1, 0, 1 }, Switch{ "quality", 0, 2, 7 }, Switch{ "in.source", 0, 2, 1 } }) {
        NightrigAmp m; setHead(m, sw.head, 0); setParam(m, "cab.on", 0); setParam(m, sw.id, sw.from);
        m.prepare(kRate, 64, 2);
        auto b = sine(2, 48000, 110, kRate, 0.1f);
        double steady = 0.0, worst = 0.0;
        for (int pos = 0; pos + 64 <= 48000; pos += 64) {
            if (pos == 24000 / 64 * 64) setParam(m, sw.id, sw.to);
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = 64;
            m.process(ctx);
        }
        // Second difference: a click is a kink, not just a louder signal.
        for (size_t i = 9602; i < 48000; ++i) {
            const double d = std::fabs(static_cast<double>(b[0][i]) - 2.0 * b[0][i - 1] + b[0][i - 2]);
            if (i < 23000 || i > 36000) steady = std::max(steady, d); else worst = std::max(worst, d);
        }
        CHECK_MSG(worst < 4.0 * steady + 2e-5, std::string(sw.id) + " head " + std::to_string(sw.head) + ": " + std::to_string(worst) + " vs " + std::to_string(steady));
    }
}

TEST("amp: noise gate silences hum between notes and opens for playing") {
    auto run = [](float amplitude) {
        NightrigAmp m; setHead(m, 6, 2); setParam(m, "gate.threshold", -50);
        m.prepare(kRate, 256, 1);
        auto b = sine(1, 48000, 100, kRate, amplitude); render(m, b, 256);
        return db(rms(b[0], 36000));
    };
    CHECK_MSG(run(0.0005f) < -80.0, std::to_string(run(0.0005f))); // -66 dBFS hum
    CHECK(run(0.05f) > -30.0);
}

TEST("amp: input source picks the right channel") {
    const auto di = guitar(kRate, 0.5);
    const std::vector<float> silent(di.size(), 0.0f);
    auto level = [&](int source, bool left) {
        NightrigAmp m; setParam(m, "in.source", static_cast<float>(source)); m.prepare(kRate, 256, 2);
        Buffer b{ left ? di : silent, left ? silent : di }; render(m, b, 256); return rms(b[1]);
    };
    CHECK(level(0, true) > 0.01); CHECK(level(0, false) < 1e-6);
    CHECK(level(1, false) > 0.01); CHECK(level(1, true) < 1e-6);
    CHECK(level(2, true) > 0.01); CHECK(level(2, false) > 0.01);
    auto mono = [&](int source) { // a mono track plays the same whatever the switch says
        NightrigAmp m; setParam(m, "in.source", static_cast<float>(source)); m.prepare(kRate, 256, 1);
        Buffer b{ di }; render(m, b, 256); return b[0];
    };
    CHECK(mono(0) == mono(2)); CHECK(mono(0) == mono(1));
}

TEST("amp: cabinets differ and roll off like speakers; user IR is conformed") {
    amp::CabDesigner d; d.prepare(kRate, 4096);
    auto magnitude = [](const std::vector<float>& ir, double f) {
        std::complex<double> s; for (size_t i = 0; i < ir.size(); ++i) s += static_cast<double>(ir[i]) * std::polar(1.0, -kTwoPi * f * static_cast<double>(i) / kRate);
        return db(std::abs(s));
    };
    std::vector<std::vector<float>> all;
    for (int c = 0; c < amp::kNumCabs; ++c) {
        std::vector<float> ir; d.design(c, {}, 0, ir);
        CHECK_MSG(magnitude(ir, 12000) < magnitude(ir, 1000) - 20.0, amp::cabSpec(c).name);
        CHECK_MSG(magnitude(ir, 30) < magnitude(ir, 120) - 10.0, amp::cabSpec(c).name);
        for (const auto& o : all) CHECK(difference(ir, o) > -20.0);
        all.push_back(ir);
    }
    // A 96 kHz user IR with leading silence arrives trimmed and at the project rate.
    std::vector<float> user(2000, 0.0f);
    for (size_t i = 0; i < 1000; ++i) user[500 + i] = std::exp(-static_cast<float>(i) / 40.0f);
    std::vector<float> ir; d.conform(user, 96000.0, ir);
    CHECK(ir.size() == 4096);
    CHECK(std::max_element(ir.begin(), ir.end()) - ir.begin() < 8);
    CHECK_NEAR(magnitude(ir, 1000) - magnitude(ir, 100), 10 * std::log10((1 + std::pow(kTwoPi * 100 * 40 / 96000, 2)) / (1 + std::pow(kTwoPi * 1000 * 40 / 96000, 2))), 0.7);

    NightrigAmp m; setParam(m, "cab.type", static_cast<float>(NightrigAmp::kCabUser));
    m.prepare(kRate, 256, 2);
    const auto di = guitar(kRate, 1.0);
    Buffer before{ di, di }; render(m, before, 256);
    m.setUserIr(all[1], kRate);
    Buffer after{ di, di }; render(m, after, 256);
    CHECK(m.hasUserIr());
    auto broken = all[1]; broken[3] = std::numeric_limits<float>::quiet_NaN(); // damaged float file
    m.setUserIr(broken, kRate);
    Buffer survives{ di, di }; render(m, survives, 256);
    CHECK(allFinite(survives, 4.0f) && rms(survives[0]) > 0.01);
    CHECK(difference(before[0], after[0]) > -20.0);
}

TEST("amp: a silent or impossible user IR is refused, the loudest channel of a file is used (NR2-05)") {
    std::vector<float> ir(2000, 0.0f); for (size_t i = 0; i < 2000; ++i) ir[i] = 0.5f * std::exp(-static_cast<float>(i) / 60.0f);
    const std::vector<float> silent(2000, 0.0f);
    const float* stereo[2] = { silent.data(), ir.data() };
    CHECK(NightrigAmp::loudestChannel(stereo, 2, 2000) == 1);
    const float* equal[2] = { ir.data(), ir.data() };
    CHECK(NightrigAmp::loudestChannel(equal, 2, 2000) == 0);
    NightrigAmp m; setParam(m, "cab.type", static_cast<float>(NightrigAmp::kCabUser));
    CHECK(m.setUserIr(ir, kRate));
    const auto play = [&] { m.prepare(kRate, 256, 2); const auto di = guitar(kRate, 0.5); Buffer b{ di, di }; render(m, b, 256); return b; };
    const auto good = play();
    CHECK(rms(good[0]) > 0.01);
    CHECK(!m.setUserIr(silent, kRate));
    for (double rate : { 0.0, 100.0, 1e9, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity() }) CHECK(!m.setUserIr(ir, rate));
    CHECK(m.hasUserIr()); CHECK(play() == good); // the one before stays
    CHECK(m.setUserIr({}, 0.0)); CHECK(!m.hasUserIr());
}

TEST("amp: extreme settings, all rates and block sizes stay finite") {
    for (double sr : { 44100.0, 96000.0, 192000.0 })
        for (int block : { 16, 32, 8192 })
            for (int h = 0; h < amp::kNumHeads; ++h) {
                NightrigAmp m; setHead(m, h, amp::headModels()[static_cast<size_t>(h)].numModes() - 1);
                for (int k = 0; k < amp::kNumKnobs; ++k) setParam(m, NightrigAmp::knobId(k), (h + k) % 3 == 0 ? 0.0f : 10.0f);
                setParam(m, "amp.gain", 10); setParam(m, "amp.master", 10); setParam(m, "in.gain", 24); setParam(m, "amp.sag", 10); setParam(m, "amp.bias", h % 2 ? 0.0f : 10.0f);
                m.prepare(sr, block, 1 + h % 2);
                auto b = noise(1 + h % 2, 8192, 77, 1.0f);
                b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[0][200] = std::numeric_limits<float>::infinity(); b[0][300] = 1e-40f;
                render(m, b, block);
                CHECK_MSG(allFinite(b, 16.0f) && rms(b[0]) > 1e-4, "sr " + std::to_string(sr) + " block " + std::to_string(block) + " head " + std::to_string(h));
            }
}

TEST("amp: silence in, silence out; deterministic") {
    for (int h = 0; h < amp::kNumHeads; ++h) {
        NightrigAmp m; setHead(m, h, 0); m.prepare(kRate, 256, 2);
        Buffer b(2, std::vector<float>(9600, 0.0f)); render(m, b, 256);
        CHECK_MSG(rms(b[0]) < 1e-6, std::to_string(h) + " idle level " + std::to_string(db(rms(b[0]))));
    }
    auto once = [] { NightrigAmp m; setHead(m, 5, 1); m.prepare(kRate, 480, 2); auto b = noise(2, 24000, 9); render(m, b, 480); return b; };
    CHECK(once() == once());
}

// --- stable formats ------------------------------------------------------------
TEST("params: amp ids match the golden list") {
    NightrigAmp m;
    std::ifstream golden(std::string(NIGHTRIG_GOLDEN_DIR) + "/amp_param_ids.txt");
    REQUIRE(golden.good());
    std::string line; int checked = 0;
    while (std::getline(golden, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line); std::string id; int num = 0; ls >> id >> num;
        const int idx = m.params().indexOf(id);
        CHECK_MSG(idx >= 0 && m.params().spec(idx).numericId == num, id);
        ++checked;
    }
    CHECK(checked == m.params().size());
}

TEST("state: amp round trip and factory presets for every head") {
    NightrigAmp a, b;
    setHead(a, 6, 2); setParam(a, "cab.type", 5); setParam(a, "cab.position", 7.25f);
    CHECK(b.loadState(a.saveState()).ok);
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));
    std::array<int, amp::kNumHeads> seen{};
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/amp")) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream f(e.path()); std::stringstream s; s << f.rdbuf();
        NightrigAmp m; auto r = m.loadState(s.str());
        CHECK_MSG(r.ok && !r.meta["name"].empty(), e.path().string());
        ++seen[static_cast<size_t>(m.params().getInt(m.params().indexOf("amp.head")))];
    }
    for (int n : seen) CHECK(n >= 1);
}

TEST("golden: amp reference renders match stored fingerprints") {
    // Loudness per 2048-sample window: portable across compilers, tight enough to catch a voicing change.
    const std::string path = std::string(NIGHTRIG_GOLDEN_DIR) + "/amp_render_fingerprints.txt";
    std::map<std::string, std::vector<double>> now;
    const auto di = guitar(kRate, 1.0);
    for (int h = 0; h < amp::kNumHeads; ++h) {
        NightrigAmp m; setHead(m, h, amp::headModels()[static_cast<size_t>(h)].startMode); m.prepare(kRate, 512, 2);
        Buffer b{ di, di }; render(m, b, 512);
        for (auto& ch : b) for (size_t w = 0; w + 2048 <= ch.size(); w += 2048) now["head" + std::to_string(h)].push_back(rms(ch, w, w + 2048));
    }
    checkFingerprints(path, "Nightrig Amp", now);
}

TEST("amp: switching the head or quality is the same at any block size (NR-06)") {
    struct Step { int at; const char* id; float value; };
    const std::vector<std::vector<Step>> plans = {
        { { 4096, "amp.head", 5 } },
        { { 4096, "quality", 2 }, { 9216, "quality", 0 } },
        { { 4096, "amp.head", 5 }, { 4352, "amp.head", 2 }, { 9216, "input.source", 1 } }, // cut short while fading out
        { { 4096, "amp.head", 5 }, { 4736, "amp.head", 2 } },                              // cut short while warming up
    };
    for (size_t plan = 0; plan < plans.size(); ++plan) {
        const auto run = [&](const std::vector<int>& blocks) {
            NightrigAmp m;
            setParam(m, "cab.on", 0); setParam(m, "amp.head", 0); // the fade alone, without the cabinet's convolution
            m.prepare(kRate, 512, 1);
            auto b = sine(1, 16384, 517, kRate, 0.1);
            size_t step = 0, k = 0;
            for (int pos = 0; pos < 16384;) {
                while (step < plans[plan].size() && plans[plan][step].at == pos) { setParam(m, plans[plan][step].id, plans[plan][step].value); ++step; }
                int n = std::min(blocks[k++ % blocks.size()], 16384 - pos);
                if (step < plans[plan].size()) n = std::min(n, plans[plan][step].at - pos); // hosts split blocks at automation points
                float* p = b[0].data() + pos;
                ProcessContext ctx; ctx.channels = &p; ctx.numChannels = 1; ctx.numSamples = n; m.process(ctx);
                pos += n;
            }
            return b[0];
        };
        const auto reference = run({ 16 });
        for (const auto& blocks : std::vector<std::vector<int>>{ { 256 }, { 512 }, { 37, 250, 1, 96, 511 } }) {
            const auto other = run(blocks); double worst = 0.0; size_t where = 0;
            for (size_t i = 0; i < other.size(); ++i) { const double d = std::fabs(static_cast<double>(other[i]) - reference[i]); if (d > worst) { worst = d; where = i; } }
            CHECK_MSG(worst < 1e-6, "plan " + std::to_string(plan) + " blocks " + std::to_string(blocks[0]) + ": " + std::to_string(worst) + " at " + std::to_string(where));
        }
    }
}
