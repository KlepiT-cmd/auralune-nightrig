#include "TestFramework.h"
#include "nightrig_native.h"
#include <cstring>
#include <string>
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
