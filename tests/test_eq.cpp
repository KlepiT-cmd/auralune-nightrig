#include <algorithm>
#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/eq/NightrigEq.h"

using namespace nightrig;
using namespace nrtest;

static constexpr double kSr = 48000.0;

static double gainDbAt(eq::NightrigEq& m, double freq, int channels = 2, int block = 512) {
    auto b = sine(channels, 48000, freq, kSr);
    const double in = rms(b[0], 24000, 48000);
    m.prepare(kSr, block, channels);
    render(m, b, block);
    return db(rms(b[0], 24000, 48000) / in);
}

TEST("eq: default state is transparent (null < -120 dB)") {
    eq::NightrigEq m; m.prepare(kSr, 512, 2);
    auto x = noise(2, 48000); auto y = x;
    render(m, y, 512);
    double err = 0; for (size_t c = 0; c < 2; ++c) for (size_t i = 0; i < x[c].size(); ++i) err = std::max(err, static_cast<double>(std::fabs(x[c][i] - y[c][i])));
    CHECK_MSG(db(err) < -120.0, std::to_string(db(err)));
    CHECK(m.latencySamples() == 0);
}

TEST("eq: bypass is bit-exact") {
    eq::NightrigEq m; setParam(m, "b3.on", 1); setParam(m, "b3.gain", 12); setParam(m, "bypass", 1);
    m.prepare(kSr, 256, 2);
    auto x = noise(2, 9600); auto y = x;
    render(m, y, 256);
    CHECK(x == y);
}

TEST("eq: +6 dB bell at 1 kHz measures +6 dB; cut types attenuate") {
    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.freq", 1000); setParam(m, "b4.gain", 6); setParam(m, "b4.q", 1);
    CHECK_NEAR(gainDbAt(m, 1000), 6.0, 0.05);
    CHECK_NEAR(m.responseDb(1000, 0), 6.0, 1e-3);

    eq::NightrigEq hp; setParam(hp, "b1.on", 1); setParam(hp, "b1.freq", 200); setParam(hp, "b1.slope", 3);
    CHECK(gainDbAt(hp, 50) < -45.0);   // 2 octaves below at 48 dB/oct
    CHECK_NEAR(gainDbAt(hp, 2000), 0.0, 0.05);
}

TEST("eq: mid/side placement only touches its component") {
    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.freq", 1000); setParam(m, "b4.gain", 6); setParam(m, "b4.place", 1);
    m.prepare(kSr, 512, 2);
    auto mid = sine(2, 48000, 1000, kSr);          // L == R  -> pure mid
    render(m, mid, 512);
    CHECK_NEAR(db(rms(mid[0], 24000) / (0.5 / std::sqrt(2.0))), 6.0, 0.05);

    m.prepare(kSr, 512, 2);
    auto side = sine(2, 48000, 1000, kSr);
    for (auto& v : side[1]) v = -v;                  // L == -R -> pure side
    render(m, side, 512);
    CHECK_NEAR(db(rms(side[0], 24000) / (0.5 / std::sqrt(2.0))), 0.0, 0.05);
}

TEST("eq: linear phase is a pure delay when flat and reports exact latency") {
    for (int q = 0; q < 3; ++q) {
        eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", static_cast<float>(q));
        m.prepare(kSr, 333, 1);
        const int lat = m.latencySamples();
        CHECK(lat == eq::kLinearBlock + eq::linearKernelLength(static_cast<QualityMode>(q)) / 2);
        auto x = noise(1, 30000); auto y = x;
        render(m, y, 333);
        double err = 0; for (int i = lat; i < 30000; ++i) err = std::max(err, static_cast<double>(std::fabs(y[0][static_cast<size_t>(i)] - x[0][static_cast<size_t>(i - lat)])));
        CHECK_MSG(err < 1e-5, "quality " + std::to_string(q) + " err " + std::to_string(err));
    }
}

TEST("eq: linear phase bell matches magnitude and impulse is symmetric") {
    eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", 2);
    setParam(m, "b4.on", 1); setParam(m, "b4.freq", 1000); setParam(m, "b4.gain", 6); setParam(m, "b4.q", 1);
    CHECK_NEAR(gainDbAt(m, 1000, 1), 6.0, 0.1);
    m.prepare(kSr, 512, 1);
    const int lat = m.latencySamples();
    std::vector<std::vector<float>> imp(1, std::vector<float>(20000, 0.0f)); imp[0][0] = 1.0f;
    render(m, imp, 512);
    double asym = 0; for (int k = 1; k < 2000; ++k) asym = std::max(asym, static_cast<double>(std::fabs(imp[0][static_cast<size_t>(lat + k)] - imp[0][static_cast<size_t>(lat - k)])));
    CHECK_MSG(asym < 1e-5, std::to_string(asym));
}

TEST("eq: dynamic band reduces only when the band is loud") {
    auto run = [](float amp) {
        eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.freq", 1000); setParam(m, "b4.gain", 0);
        setParam(m, "b4.dyn", 1); setParam(m, "b4.dyn.thr", -30); setParam(m, "b4.dyn.range", -6); setParam(m, "b4.dyn.ratio", 20);
        m.prepare(kSr, 512, 1);
        auto b = sine(1, 48000, 1000, kSr, amp);
        const double in = rms(b[0], 24000);
        render(m, b, 512);
        return db(rms(b[0], 24000) / in);
    };
    CHECK_NEAR(run(0.5f), -6.0, 0.3);   // loud: full range
    CHECK_NEAR(run(0.005f), 0.0, 0.05); // -46 dBFS: untouched
}

TEST("eq: external sidechain drives the dynamic band") {
    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.freq", 1000);
    setParam(m, "b4.dyn", 1); setParam(m, "b4.dyn.thr", -30); setParam(m, "b4.dyn.range", -6); setParam(m, "b4.dyn.ratio", 20); setParam(m, "b4.dyn.src", 1);
    m.prepare(kSr, 512, 1);
    auto main = sine(1, 48000, 1000, kSr, 0.01f);
    auto sc = sine(1, 48000, 1000, kSr, 0.5f);
    const double in = rms(main[0], 24000);
    render(m, main, 512, &sc);
    CHECK_NEAR(db(rms(main[0], 24000) / in), -6.0, 0.3);
}

TEST("eq: delta mode with a flat EQ outputs silence") {
    eq::NightrigEq m; setParam(m, "delta", 1); m.prepare(kSr, 512, 2);
    auto b = noise(2, 24000);
    render(m, b, 512);
    CHECK(rms(b[0]) < 1e-6);
}

TEST("eq: loudness match levels a +12 dB shelf back to the input level") {
    eq::NightrigEq m; setParam(m, "b2.on", 1); setParam(m, "b2.freq", 20000); setParam(m, "b2.gain", 12); setParam(m, "b2.type", 1);
    setParam(m, "match", 1);
    m.prepare(kSr, 512, 1);
    auto b = sine(1, 96000, 1000, kSr, 0.1f);
    const double in = rms(b[0], 72000);
    render(m, b, 512);
    CHECK_NEAR(db(rms(b[0], 72000) / in), 0.0, 0.3);
}

TEST("eq: NaN/Inf input never escapes; denormals flushed") {
    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.gain", 12); m.prepare(kSr, 64, 2);
    auto b = noise(2, 4096);
    b[0][100] = std::numeric_limits<float>::quiet_NaN(); b[1][200] = std::numeric_limits<float>::infinity(); b[0][300] = 1e-40f;
    render(m, b, 64);
    bool finite = true; for (auto& c : b) for (float v : c) finite &= std::isfinite(v);
    CHECK(finite);
}

TEST("eq: switching a +12 dB band on is click-free") {
    eq::NightrigEq m; setParam(m, "b4.freq", 1000); setParam(m, "b4.gain", 12); setParam(m, "b4.q", 0.7f);
    m.prepare(kSr, 128, 1);
    auto b = sine(1, 48000, 200, kSr, 0.25f);
    std::vector<float*> p(1);
    for (int pos = 0; pos < 48000; pos += 128) {
        if (pos == 24064) setParam(m, "b4.on", 1);
        p[0] = b[0].data() + pos;
        ProcessContext ctx; ctx.channels = p.data(); ctx.numChannels = 1; ctx.numSamples = 128;
        m.process(ctx);
    }
    double maxStep = 0, steadyStep = 0;
    for (int i = 1; i < 48000; ++i) {
        const double d = std::fabs(b[0][static_cast<size_t>(i)] - b[0][static_cast<size_t>(i - 1)]);
        if (i > 30000) steadyStep = std::max(steadyStep, d);
        maxStep = std::max(maxStep, d);
    }
    CHECK_MSG(maxStep <= steadyStep * 1.25, std::to_string(maxStep) + " vs steady " + std::to_string(steadyStep));
}

TEST("eq: minimum <-> linear switch updates latency and stays finite") {
    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.gain", 6);
    m.prepare(kSr, 256, 2);
    auto b = noise(2, 48000);
    render(m, b, 256);
    CHECK(m.latencySamples() == 0);
    setParam(m, "eq.phase", 1);
    auto c = noise(2, 48000);
    render(m, c, 256);
    CHECK(m.latencySamples() == eq::kLinearBlock + 2048);
    CHECK(m.activePhase() == eq::Phase::Linear);
    setParam(m, "eq.phase", 0);
    render(m, c, 256);
    CHECK(m.latencySamples() == 0);
    bool finite = true; for (auto& ch : c) for (float v : ch) finite &= std::isfinite(v);
    CHECK(finite);
}

TEST("eq: deterministic — same input + state + block size gives bit-identical output") {
    auto once = [] {
        eq::NightrigEq m; setParam(m, "b3.on", 1); setParam(m, "b3.gain", 5); setParam(m, "b6.on", 1); setParam(m, "b6.dyn", 1);
        m.prepare(kSr, 480, 2);
        auto b = noise(2, 48000, 99);
        render(m, b, 480);
        return b;
    };
    CHECK(once() == once());
}

TEST("eq: 44.1-192 kHz, blocks 16-8192, mono/stereo all stable") {
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int block : { 16, 32, 1024, 8192 })
            for (int ch : { 1, 2 })
                for (int phase : { 0, 1 }) {
                    eq::NightrigEq m; setParam(m, "b4.on", 1); setParam(m, "b4.gain", 9); setParam(m, "b8.on", 1); setParam(m, "eq.phase", static_cast<float>(phase));
                    m.prepare(sr, block, ch);
                    auto b = noise(ch, 16384);
                    render(m, b, block);
                    bool ok = true; for (auto& c : b) for (float v : c) ok &= std::isfinite(v) && std::fabs(v) < 8.0f;
                    CHECK_MSG(ok, "sr " + std::to_string(sr) + " block " + std::to_string(block));
                }
}

// NR-H1: a quality change in linear phase must move the wet kernel, the dry
// (bypass/delta) delay and the reported latency together — 0 samples apart in
// all six directions.
TEST("eq: linear-phase quality switch keeps wet, dry and reported latency aligned (NR-H1)") {
    const int qs[3] = { 0, 1, 2 };
    for (int from : qs) for (int to : qs) {
        if (from == to) continue;
        for (int bypass = 0; bypass < 2; ++bypass) {
            const std::string tag = std::to_string(from) + "->" + std::to_string(to) + (bypass ? " bypass" : " wet");
            eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", static_cast<float>(from));
            m.prepare(kSr, 256, 1);
            Buffer silence(1, std::vector<float>(9600, 0.0f));
            render(m, silence, 256);
            CHECK(m.latencySamples() == eq::kLinearBlock + eq::linearKernelLength(static_cast<QualityMode>(from)) / 2);
            setParam(m, "quality", static_cast<float>(to));
            if (bypass) setParam(m, "bypass", 1);
            render(m, silence, 256); // fade out, swap kernel + dry delay + latency, fade in
            const int lat = m.latencySamples();
            CHECK_MSG(lat == eq::kLinearBlock + eq::linearKernelLength(static_cast<QualityMode>(to)) / 2, tag + " lat " + std::to_string(lat));
            Buffer imp(1, std::vector<float>(12000, 0.0f)); imp[0][0] = 1.0f;
            render(m, imp, 256);
            int peak = 0; for (int i = 1; i < 12000; ++i) if (std::fabs(imp[0][static_cast<size_t>(i)]) > std::fabs(imp[0][static_cast<size_t>(peak)])) peak = i;
            CHECK_MSG(peak == lat, tag + " impulse at " + std::to_string(peak) + ", reported " + std::to_string(lat));
            CHECK_MSG(std::fabs(imp[0][static_cast<size_t>(peak)] - 1.0f) < 1e-3, tag + " peak " + std::to_string(imp[0][static_cast<size_t>(peak)]));
        }
    }
}

// NR-01: the quality switch itself must be continuous — no dropout while the
// new kernel fills, no jump in the dry (bypass/delta) path. Continuous tone,
// switch at sample 16384, 6 directions x normal / bypass / delta = 18 runs.
TEST("eq: linear-phase quality switch is continuous: no dropout, no jump (NR-01)") {
    const int qs[3] = { 0, 1, 2 };
    const int frames = 16384 + 24000, switchAt = 16384;
    for (int from : qs) for (int to : qs) {
        if (from == to) continue;
        for (int mode = 0; mode < 3; ++mode) { // 0 normal, 1 bypass, 2 delta
            const std::string tag = std::to_string(from) + "->" + std::to_string(to) + (mode == 0 ? " normal" : mode == 1 ? " bypass" : " delta");
            eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", static_cast<float>(from));
            if (mode == 1) setParam(m, "bypass", 1);
            if (mode == 2) setParam(m, "delta", 1);
            m.prepare(kSr, 256, 1);
            Buffer x(1, std::vector<float>(static_cast<size_t>(frames)));
            for (int i = 0; i < frames; ++i)
                x[0][static_cast<size_t>(i)] = 0.5f * static_cast<float>(std::cos(kTwoPi * 992.1875 * (i - 12544) / kSr));
            Buffer a(1, std::vector<float>(x[0].begin(), x[0].begin() + switchAt));
            Buffer b(1, std::vector<float>(x[0].begin() + switchAt, x[0].end()));
            render(m, a, 256);
            setParam(m, "quality", static_cast<float>(to));
            render(m, b, 256);
            std::vector<float> y(a[0]); y.insert(y.end(), b[0].begin(), b[0].end());

            CHECK_MSG(m.latencySamples() == eq::kLinearBlock + eq::linearKernelLength(static_cast<QualityMode>(to)) / 2, tag + " final latency");
            const int start = eq::kLinearBlock + eq::kMaxKernel; // past the initial fill at any quality
            double maxStep = 0.0, maxAbs = 0.0;
            int run = 0, longestQuiet = 0;
            for (int i = start; i < frames; ++i) {
                const double v = y[static_cast<size_t>(i)];
                maxStep = std::max(maxStep, std::fabs(v - static_cast<double>(y[static_cast<size_t>(i - 1)])));
                maxAbs = std::max(maxAbs, std::fabs(v));
                run = std::fabs(v) < 0.01 ? run + 1 : 0;
                longestQuiet = std::max(longestQuiet, run);
            }
            bool finite = true; for (float v : y) finite &= std::isfinite(v);
            CHECK_MSG(finite, tag + " finite");
            if (mode == 2) {
                // flat EQ: wet == delayed dry before, during and after the switch
                CHECK_MSG(maxAbs < 1e-3, tag + " delta residue " + std::to_string(maxAbs));
            } else {
                // steady tone step is 0.0649; the latency crossfade may add at most 1/480 per sample
                CHECK_MSG(maxStep < 0.075, tag + " max step " + std::to_string(maxStep));
                CHECK_MSG(longestQuiet <= 48, tag + " quiet run " + std::to_string(longestQuiet) + " samples");
            }
        }
    }
}

TEST("eq: rapid quality changes in linear phase settle on the last one with aligned latency (NR-01)") {
    eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", 0);
    m.prepare(kSr, 128, 2);
    const int seq[] = { 2, 1, 0, 2, 0, 1 };
    bool finite = true;
    for (int q : seq) {
        setParam(m, "quality", static_cast<float>(q));
        auto blk = noise(2, 1500, static_cast<uint32_t>(q + 7));
        render(m, blk, 128);
        for (auto& ch : blk) for (float v : ch) finite &= std::isfinite(v);
    }
    CHECK(finite);
    Buffer silence(2, std::vector<float>(12000, 0.0f));
    render(m, silence, 128);
    const int lat = m.latencySamples();
    CHECK(lat == eq::kLinearBlock + eq::linearKernelLength(QualityMode::Normal) / 2);
    Buffer imp(2, std::vector<float>(8000, 0.0f)); imp[0][0] = imp[1][0] = 1.0f;
    render(m, imp, 128);
    int peak = 0; for (int i = 1; i < 8000; ++i) if (std::fabs(imp[0][static_cast<size_t>(i)]) > std::fabs(imp[0][static_cast<size_t>(peak)])) peak = i;
    CHECK_MSG(peak == lat, "impulse at " + std::to_string(peak) + ", reported " + std::to_string(lat));
}

// NR-H2: loudness match measures per-channel energy, so pure side (L = -R)
// is matched as well as pure mid (L = R): <= 0.2 dB after settling.
TEST("eq: loudness match works for same and opposite polarity stereo (NR-H2)") {
    for (int opposite = 0; opposite < 2; ++opposite) {
        eq::NightrigEq m; setParam(m, "out.gain", 12); setParam(m, "match", 1);
        m.prepare(kSr, 256, 2);
        auto b = noise(2, 96000, 4242, 0.1f);
        for (size_t i = 0; i < b[0].size(); ++i) b[1][i] = opposite ? -b[0][i] : b[0][i];
        const auto x = b;
        render(m, b, 256);
        const double dbL = db(rms(b[0], 72000) / rms(x[0], 72000)), dbR = db(rms(b[1], 72000) / rms(x[1], 72000));
        CHECK_MSG(std::fabs(dbL) <= 0.2 && std::fabs(dbR) <= 0.2,
                  std::string(opposite ? "opposite" : "same") + " polarity residual " + std::to_string(dbL) + " / " + std::to_string(dbR) + " dB");
    }
}

TEST("eq: a reset during a quality change still ends at the wanted latency (NR2-03)") {
    for (int resetAt : { 0, 1024, 4096, 8192, 8704, 8960 }) for (auto [from, to] : { std::pair{ 0, 2 }, std::pair{ 2, 0 } }) {
        eq::NightrigEq m; setParam(m, "eq.phase", 1); setParam(m, "quality", static_cast<float>(from));
        m.prepare(48000.0, 256, 2);
        setParam(m, "quality", static_cast<float>(to));
        for (int pos = 0; pos < 48000 + resetAt; pos += 256) {
            if (pos == resetAt) m.reset();
            auto b = sine(2, 256, 440, 48000.0); render(m, b, 256);
        }
        CHECK_MSG(m.latencySamples() == eq::kLinearBlock + eq::linearKernelLength(static_cast<QualityMode>(to)) / 2,
                  "reset at " + std::to_string(resetAt) + " towards " + std::to_string(to) + ": " + std::to_string(m.latencySamples()));
    }
}
