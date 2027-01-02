// Rules every module has to keep, checked on all of them.
#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/modules/Registry.h"
#include "nightrig/pedals/HybridFx.h"

#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

using namespace nightrig;
using namespace nrtest;

static constexpr double kFs = 48000.0;
static const char* const kEffects[] = { "keysfx", "drumfx", "vocalfx", "bass", "acousticfx" }; // modules that follow the song position or tempo

static void allOff(Module& m) {
    for (int i = 0; i < m.params().size(); ++i) if (m.params().spec(i).kind == ParamKind::Bool) m.params().set(i, 0.0f);
}

TEST("shared: a bad song position or tempo does no lasting harm (NR2-01)") {
    constexpr double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    struct Bad { double bpm, beat; };
    const auto run = [](const char* id, int type, const Bad* bad) {
        auto m = createModule(std::string("nightrig.") + id); allOff(*m);
        for (const char* s : { "delay.on", "reverb.on" }) setParam(*m, s, 1);
        if (m->params().indexOf("chop.on") >= 0) { setParam(*m, "chop.on", 1); setParam(*m, "chop.type", static_cast<float>(type));
            if (m->params().indexOf("delay.sync") >= 0) setParam(*m, "delay.sync", 1); }
        else setParam(*m, "delay.sync", static_cast<float>(type)); // no chop: the echo follows the tempo
        setParam(*m, "delay.mix", 4); setParam(*m, "reverb.mix", 4);
        m->prepare(kFs, 480, 2);
        auto b = sine(2, 3 * 48000, 440, kFs);
        for (int pos = 0; pos < 3 * 48000; pos += 480) {
            float* p[2] = { b[0].data() + pos, b[1].data() + pos };
            ProcessContext ctx; ctx.channels = p; ctx.numChannels = 2; ctx.numSamples = 480; ctx.playing = true;
            ctx.bpm = 120.0; ctx.beat = pos * 120.0 / (60.0 * kFs);
            if (bad != nullptr && pos >= 48000 && pos < 52800) { ctx.bpm = bad->bpm; ctx.beat = bad->beat; }
            m->process(ctx);
        }
        for (float v : b[0]) if (!std::isfinite(v)) return -1.0;
        return rms(b[0], 2 * 48000, 3 * 48000);
    };
    const Bad cases[] = { { 120, nan }, { 120, inf }, { 120, -inf }, { 120, 1e300 }, { 120, 1e18 }, { nan, 0 }, { inf, 2 }, { nan, nan }, { -5, 2 }, { 1e-307, 2 } };
    for (const char* id : kEffects) for (int type = 0; type < 4; ++type) {
        const double clean = run(id, type, nullptr);
        CHECK(clean > 0.01);
        for (const auto& c : cases) { const double r = run(id, type, &c); CHECK_MSG(std::fabs(r / clean - 1.0) < 0.1, std::string(id) + " type " + std::to_string(type) + " bpm " + std::to_string(c.bpm) + " beat " + std::to_string(c.beat) + ": " + std::to_string(r) + " vs " + std::to_string(clean)); }
    }
}

TEST("shared: beatAt drops a tempo or position that is no use (NR2-01)") {
    constexpr double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    const auto at = [](double bpm, double beat) { ProcessContext ctx; ctx.playing = true; ctx.bpm = bpm; ctx.beat = beat; return pedals::beatAt(ctx, 24000, kFs); };
    for (double bpm : { nan, inf, -5.0, 0.0, 1e-307, 1e5 }) { const auto b = at(bpm, 1.0); CHECK_MSG(b.bpm <= 0.0 && !b.playing, std::to_string(bpm)); }
    for (double beat : { nan, inf, -inf, 1e18, 1e300 }) { const auto b = at(120.0, beat); CHECK_MSG(b.bpm > 119.0 && !b.playing, std::to_string(beat)); }
    const auto good = at(120.0, 3.0);
    CHECK(good.playing); CHECK_NEAR(good.position, 4.0, 1e-9);
}

TEST("shared: switching the drive is the same at any block size (NR-06)") {
    struct Step { int at; const char* id; float value; };
    const std::vector<std::vector<Step>> plans = {
        { { 4096, "drive.on", 1 } },
        { { 4096, "drive.on", 1 }, { 9216, "drive.on", 0 } },
        { { 2048, "drive.on", 1 }, { 6144, "quality", 2 }, { 11264, "quality", 0 } },
        { { 2048, "drive.on", 1 }, { 2304, "drive.on", 0 }, { 5120, "drive.on", 1 }, { 5376, "quality", 0 } }, // cut short while warming up
    };
    for (const char* id : kEffects) for (size_t plan = 0; plan < plans.size(); ++plan) {
        const auto run = [&](std::vector<int> blocks) {
            auto m = createModule(std::string("nightrig.") + id); allOff(*m);
            setParam(*m, "drive.gain", 7); setParam(*m, "drive.level", 6);
            m->prepare(kFs, 512, 1);
            auto b = sine(1, 16384, 517, kFs);
            size_t step = 0, k = 0;
            for (int pos = 0; pos < 16384;) {
                while (step < plans[plan].size() && plans[plan][step].at == pos) { setParam(*m, plans[plan][step].id, plans[plan][step].value); ++step; }
                int n = std::min(blocks[k++ % blocks.size()], 16384 - pos);
                if (step < plans[plan].size()) n = std::min(n, plans[plan][step].at - pos); // hosts split blocks at automation points
                float* p = b[0].data() + pos;
                ProcessContext ctx; ctx.channels = &p; ctx.numChannels = 1; ctx.numSamples = n; m->process(ctx);
                pos += n;
            }
            return b[0];
        };
        const auto reference = run({ 16 });
        for (const auto& blocks : std::vector<std::vector<int>>{ { 256 }, { 512 }, { 37, 250, 1, 96, 511 } }) {
            const auto other = run(blocks); double worst = 0.0;
            for (size_t i = 0; i < other.size(); ++i) worst = std::max(worst, std::fabs(static_cast<double>(other[i]) - reference[i]));
            CHECK_MSG(worst < 1e-6, std::string(id) + " plan " + std::to_string(plan) + " blocks " + std::to_string(blocks[0]) + ": " + std::to_string(worst));
        }
    }
}

TEST("shared: no combination of settings reports a tail above 30 s (NR2-09)") {
    for (const auto& info : availableModules()) {
        auto m = createModule(info.id);
        for (bool high : { false, true }) {
            for (int i = 0; i < m->params().size(); ++i) { const auto& s = m->params().spec(i); m->params().set(i, high || s.kind == ParamKind::Bool ? s.max : s.min); }
            m->prepare(kFs, 512, 2);
            auto b = noise(2, 4096); render(*m, b, 512);
            CHECK_MSG(m->tailSeconds() > 0.0 && m->tailSeconds() <= 30.0, info.id + ": " + std::to_string(m->tailSeconds()));
        }
    }
}

TEST("shared: every factory preset names every parameter (NR2-11)") {
    int seen = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(NIGHTRIG_PRESET_DIR)) {
        if (e.path().extension() != ".nrpreset") continue;
        std::ifstream f(e.path()); std::stringstream text; text << f.rdbuf();
        StateMap map; std::string error;
        CHECK(state::parse(text.str(), map, error));
        auto m = createModule(map["module"]); REQUIRE(m != nullptr);
        for (int i = 0; i < m->params().size(); ++i) CHECK_MSG(map.count(m->params().spec(i).id) == 1, e.path().filename().string() + " lacks " + m->params().spec(i).id);
        ++seen;
    }
    CHECK(seen >= 63);
}

TEST("shared: loudness match works for same and opposite polarity stereo (NR2-02)") {
    for (const char* id : kEffects) for (bool opposite : { false, true }) {
        auto m = createModule(std::string("nightrig.") + id); allOff(*m);
        setParam(*m, "out.gain", 12); setParam(*m, "match", 1);
        m->prepare(kFs, 256, 2);
        auto b = noise(2, 96000, 4242, 0.1f);
        for (size_t i = 0; i < b[0].size(); ++i) b[1][i] = opposite ? -b[0][i] : b[0][i];
        const auto x = b;
        render(*m, b, 256);
        for (size_t c = 0; c < 2; ++c) CHECK_MSG(std::fabs(db(rms(b[c], 72000) / rms(x[c], 72000))) <= 0.2, std::string(id) + (opposite ? " opposite" : " same"));
    }
}

TEST("shared: the first render with the chopper or synced echo on equals the later ones") {
    for (const char* id : kEffects) for (int rate = 0; rate < 6; ++rate) {
        auto m = createModule(std::string("nightrig.") + id); allOff(*m);
        if (m->params().indexOf("chop.on") >= 0) { setParam(*m, "chop.on", 1); setParam(*m, "chop.rate", static_cast<float>(rate)); }
        else { setParam(*m, "delay.on", 1); setParam(*m, "delay.sync", static_cast<float>(rate)); }
        std::vector<float> first;
        for (int pass = 0; pass < 2; ++pass) {
            m->prepare(kFs, 512, 1);
            auto b = sine(1, 9600, 440, kFs);
            render(*m, b, 512);
            if (pass == 0) first = b[0];
            else CHECK_MSG(b[0] == first, std::string(id) + " rate " + std::to_string(rate));
        }
    }
}
