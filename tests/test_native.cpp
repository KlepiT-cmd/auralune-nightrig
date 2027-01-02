#include "TestFramework.h"
#include "nightrig_native.h"
#include <atomic>
#include <cstring>
#include <limits>
#include <string>
#include <thread>
#include <vector>

TEST("native ABI: enumerate, create, process, state round trip") {
    CHECK(nr_abi_version() == NR_ABI_VERSION);
    REQUIRE(nr_module_count() >= 1);
    CHECK(std::string(nr_module_id(0)) == "nightrig.eq");
    CHECK(nr_create("does.not.exist") == nullptr);

    nr_instance* a = nr_create("nightrig.eq");
    REQUIRE(a != nullptr);
    CHECK(nr_prepare(a, 48000.0, 256, 2) == 1);
    CHECK(nr_supports_sidechain(a) == 1);
    const int gain = nr_param_index(a, "b4.gain");
    REQUIRE(gain >= 0);
    nr_param_info info{};
    CHECK(nr_param_info_get(a, gain, &info) == 1);
    CHECK(info.numeric_id == 404);
    CHECK(std::string(nr_param_choice(a, nr_param_index(a, "b4.type"), 0)) == "Bell");
    nr_param_set(a, nr_param_index(a, "b4.on"), 1.0f);
    nr_param_set(a, gain, 4.5f);

    std::vector<float> l(256, 0.1f), r(256, -0.1f);
    float* ch[2] = { l.data(), r.data() };
    nr_process(a, ch, 2, 256, nullptr, 0);
    CHECK(nr_latency_samples(a) == 0);

    const size_t need = nr_state_save(a, nullptr, 0);
    std::vector<char> buf(need);
    CHECK(nr_state_save(a, buf.data(), buf.size()) == need);
    nr_instance* b = nr_create("nightrig.eq");
    CHECK(nr_state_load(b, buf.data(), std::strlen(buf.data())) == 1);
    CHECK(nr_param_get(b, gain) == 4.5f);

    std::vector<float> spec(4096);
    double binHz = 0;
    CHECK(nr_spectrum_get(a, spec.data(), 4096, &binHz) > 0);
    CHECK(binHz > 0.0);
    nr_destroy(a); nr_destroy(b);
}

TEST("native ABI: impossible arguments are refused (NR2-12)") {
    nr_instance* a = nr_create("nightrig.keysfx"); REQUIRE(a != nullptr);
    for (double rate : { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -48000.0, 0.0, 1.0, 1e12 }) CHECK(nr_prepare(a, rate, 256, 2) == 0);
    CHECK(nr_prepare(a, 48000.0, 0, 2) == 0); CHECK(nr_prepare(a, 48000.0, std::numeric_limits<int>::max(), 2) == 0); CHECK(nr_prepare(a, 48000.0, 256, 0) == 0);
    CHECK(nr_prepare(a, 48000.0, 256, 2) == 1);
    nr_param_set(a, 0, std::numeric_limits<float>::quiet_NaN()); CHECK(nr_param_get(a, 0) == nr_param_get(a, 0));
    nr_process(a, nullptr, 2, 256, nullptr, 0);
    nr_destroy(a);
}

TEST("native ABI: preparing and background updates can overlap (NR2-06)") {
    nr_instance* a = nr_create("nightrig.amp"); REQUIRE(a != nullptr);
    CHECK(nr_prepare(a, 48000.0, 256, 2) == 1);
    std::atomic<bool> stop{ false };
    std::thread worker([&] { const int mic = nr_param_index(a, "cab.position"); for (int i = 0; !stop; ++i) { nr_param_set(a, mic, static_cast<float>(i % 10)); nr_update_nonrealtime(a); } });
    for (int i = 0; i < 12; ++i) CHECK(nr_prepare(a, i % 2 ? 48000.0 : 96000.0, 256, 2) == 1);
    stop = true; worker.join(); nr_destroy(a);
}

TEST("native ABI 2: song position, offline and the user's cabinet") {
    // A tempo-synced effect sounds different at another place of the song.
    const auto render = [](double beat, bool playing) {
        nr_instance* a = nr_create("nightrig.keysfx");
        nr_prepare(a, 48000.0, 256, 2);
        for (int i = 0; i < nr_param_count(a); ++i) { nr_param_info p{}; nr_param_info_get(a, i, &p); if (p.kind == NR_PARAM_BOOL) nr_param_set(a, i, 1.0f); }
        nr_set_offline(a, 1);
        double sum = 0.0;
        for (int b = 0; b < 100; ++b) {
            std::vector<float> l(256, 0.2f), r(256, 0.2f); float* ch[2] = { l.data(), r.data() };
            for (int i = 0; i < 256; i += 2) l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = -0.2f;
            nr_update_nonrealtime(a);
            nr_set_transport(a, 120.0, beat + b * 256.0 / 24000.0, playing ? 1 : 0);
            nr_process(a, ch, 2, 256, nullptr, 0);
            for (float x : l) sum += static_cast<double>(x) * (b + 1);
        }
        nr_destroy(a);
        return sum;
    };
    const double here = render(0.0, true), again = render(0.0, true);
    CHECK(!(here < again) && !(here > again));
    const double later = render(0.37, true); CHECK(later < here || later > here);

    nr_instance* a = nr_create("nightrig.amp"); REQUIRE(a != nullptr);
    CHECK(nr_supports_ir(a) == 1);
    const std::vector<float> ir = { 1.0f, 0.5f, 0.25f, 0.0f, 0.1f };
    CHECK(nr_ir_set(a, ir.data(), static_cast<int>(ir.size()), 48000.0) == 1);
    CHECK(nr_ir_set(a, ir.data(), static_cast<int>(ir.size()), 0.0) == 0);
    CHECK(nr_ir_set(a, nullptr, 5, 48000.0) == 0);
    CHECK(nr_ir_set(a, nullptr, 0, 0.0) == 1);
    CHECK(nr_update_interval(a) >= 0.0);
    nr_set_transport(a, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1);
    nr_destroy(a);
    nr_instance* eq = nr_create("nightrig.eq"); REQUIRE(eq != nullptr);
    CHECK(nr_supports_ir(eq) == 0); CHECK(nr_ir_set(eq, ir.data(), 5, 48000.0) == 0);
    CHECK(nr_param_automatable(eq, -1) == 0);
    nr_destroy(eq);
}

TEST("native ABI: gain reduction of the drum effect's compressor") {
    nr_instance* a = nr_create("nightrig.drumfx"); REQUIRE(a != nullptr);
    CHECK(nr_prepare(a, 48000.0, 256, 2) == 1);
    nr_param_set(a, nr_param_index(a, "comp.on"), 1.0f);
    nr_param_set(a, nr_param_index(a, "comp.squash"), 10.0f);
    float db = -1.0f;
    for (int b = 0; b < 200; ++b) {
        std::vector<float> l(256, b % 2 ? 0.9f : -0.9f), r = l; float* ch[] = { l.data(), r.data() };
        nr_process(a, ch, 2, 256, nullptr, 0);
    }
    CHECK(nr_gain_reduction(a, &db) == 1); CHECK(db > 1.0f);
    CHECK(nr_gain_reduction(a, nullptr) == 0);
    nr_destroy(a);
    nr_instance* eq = nr_create("nightrig.eq"); REQUIRE(eq != nullptr);
    CHECK(nr_gain_reduction(eq, &db) == 0);
    nr_destroy(eq);
}

TEST("native ABI: an update before the first prepare does nothing") {
    for (int m = 0; m < nr_module_count(); ++m) {
        nr_instance* a = nr_create(nr_module_id(m)); REQUIRE(a != nullptr);
        CHECK(nr_update_nonrealtime(a) == 0);
        CHECK(nr_prepare(a, 48000.0, 256, 2) == 1);
        nr_update_nonrealtime(a);
        nr_destroy(a);
    }
}
