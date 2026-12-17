#include "TestFramework.h"
#include <cstring>

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    for (auto& c : nrtest::registry()) {
        if (filter && c.name.find(filter) == std::string::npos) continue;
        nrtest::currentFailed() = false;
        c.fn();
        ++run;
        std::printf("[%s] %s\n", nrtest::currentFailed() ? "FAIL" : " ok ", c.name.c_str());
        if (nrtest::currentFailed()) ++nrtest::failures();
    }
    std::printf("\n%d test(s), %d failed\n", run, nrtest::failures());
    return nrtest::failures() == 0 && run > 0 ? 0 : 1;
}
