#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/core/State.h"
#include "nightrig/eq/NightrigEq.h"

#include <fstream>
#include <sstream>

using namespace nightrig;
using namespace nrtest;

#ifndef NIGHTRIG_GOLDEN_DIR
#error "NIGHTRIG_GOLDEN_DIR must be defined"
#endif

static std::string readFile(const std::string& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

TEST("params: stable ids match the golden list (never rename/renumber)") {
    eq::NightrigEq m;
    std::istringstream golden(readFile(std::string(NIGHTRIG_GOLDEN_DIR) + "/eq_param_ids.txt"));
    std::string line; int checked = 0;
    while (std::getline(golden, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line); std::string id; int num = 0; ls >> id >> num;
        const int idx = m.params().indexOf(id);
        CHECK_MSG(idx >= 0, "missing parameter " + id);
        if (idx >= 0) CHECK_MSG(m.params().spec(idx).numericId == num, "renumbered " + id);
        ++checked;
    }
    CHECK(checked > 0);
    CHECK_MSG(checked == m.params().size(), "new parameters must be appended to tests/golden/eq_param_ids.txt");
}

TEST("params: normalisation round trip incl. log ranges and choices") {
    eq::NightrigEq m;
    for (int i = 0; i < m.params().size(); ++i) {
        const auto& s = m.params().spec(i);
        for (float n : { 0.0f, 0.25f, 0.5f, 1.0f }) {
            const float v = s.fromNormalised(n);
            CHECK(v >= s.min && v <= s.max);
            if (s.kind == ParamKind::Float) CHECK_NEAR(s.toNormalised(v), n, 1e-4);
        }
    }
    const auto& f = m.params().spec(m.params().indexOf("b1.freq"));
    CHECK_NEAR(f.fromNormalised(0.5f), 632.46, 0.5); // geometric centre of 20..20k
}

TEST("state: round trip is exact; unknown keys ignored; missing keys default") {
    eq::NightrigEq a, b;
    setParam(a, "b3.on", 1); setParam(a, "b3.gain", 4.25f); setParam(a, "b3.freq", 1234.567f); setParam(a, "eq.phase", 1);
    const auto text = a.saveState({ { "name", "Test" } });
    auto r = b.loadState(text + "future.param=3\n");
    CHECK(r.ok);
    CHECK(r.meta["name"] == "Test");
    for (int i = 0; i < a.params().size(); ++i) CHECK(a.params().get(i) == b.params().get(i));

    eq::NightrigEq c;
    setParam(c, "b5.gain", 9);
    CHECK(c.loadState("NIGHTRIG-STATE\nmodule=nightrig.eq\nversion=1\nb1.on=1\n").ok);
    CHECK(c.params().get(c.params().indexOf("b5.gain")) == 0.0f);
    CHECK(c.params().getBool(c.params().indexOf("b1.on")));
}

TEST("state: rejects wrong module, newer versions and garbage") {
    eq::NightrigEq m;
    CHECK(!m.loadState("NIGHTRIG-STATE\nmodule=nightrig.amp\nversion=1\n").ok);
    CHECK(!m.loadState("NIGHTRIG-STATE\nmodule=nightrig.eq\nversion=99\n").ok);
    CHECK(!m.loadState("hello").ok);
    CHECK(!m.loadState("").ok);
}

TEST("state: migration chain upgrades old versions in order") {
    ParameterStore p({ ParamSpec::floating("gain", 1, "Gain", -24, 24, 0, "dB") });
    std::vector<Migration> migs = {
        { 3, [](StateMap& m) { m["gain"] = std::to_string(std::stof(m["gain"]) * 2.0f); } },
        { 2, [](StateMap& m) { m["gain"] = m["old_gain"]; } },
    };
    auto r = state::deserialise("NIGHTRIG-STATE\nmodule=x\nversion=1\nold_gain=3\n", p, "x", 3, migs);
    CHECK(r.ok); CHECK(r.loadedVersion == 1);
    CHECK(p.get(0) == 6.0f);
}

TEST("state: golden v1 file from the first release format still loads") {
    eq::NightrigEq m;
    const auto r = m.loadState(readFile(std::string(NIGHTRIG_GOLDEN_DIR) + "/eq_state_v1.nrstate"));
    CHECK(r.ok);
    CHECK(m.params().getBool(m.params().indexOf("b4.on")));
    CHECK(m.params().get(m.params().indexOf("b4.gain")) == -3.5f);
    CHECK(m.params().getInt(m.params().indexOf("b4.place")) == 1);
}

TEST("state: diff lists changed keys (preset diff view)") {
    StateMap a{ { "x", "1" }, { "y", "2" } }, b{ { "x", "1" }, { "y", "3" }, { "z", "0" } };
    const auto d = state::diff(a, b);
    CHECK(d.size() == 2);
}

#include <filesystem>
TEST("state: every factory preset loads and is labelled") {
    int n = 0;
    for (const auto& e : std::filesystem::directory_iterator(std::string(NIGHTRIG_PRESET_DIR) + "/eq")) {
        if (e.path().extension() != ".nrpreset") continue;
        eq::NightrigEq m;
        auto r = m.loadState(readFile(e.path().string()));
        CHECK_MSG(r.ok, e.path().string());
        CHECK_MSG(!r.meta["name"].empty(), e.path().string());
        ++n;
    }
    CHECK(n >= 1);
}
