// Tiny dependency-free test framework (keeps the core buildable offline).
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace nrtest {

struct Case { std::string name; std::function<void()> fn; };
inline std::vector<Case>& registry() { static std::vector<Case> r; return r; }
inline int& failures() { static int f = 0; return f; }
inline bool& currentFailed() { static bool b = false; return b; }

struct Registrar { Registrar(const char* n, std::function<void()> f) { registry().push_back({ n, std::move(f) }); } };

inline void fail(const char* file, int line, const std::string& msg) {
    std::printf("    FAIL %s:%d: %s\n", file, line, msg.c_str());
    currentFailed() = true;
}

} // namespace nrtest

#define NR_CAT2(a, b) a##b
#define NR_CAT(a, b) NR_CAT2(a, b)
#define TEST(name) \
    static void NR_CAT(test_fn_, __LINE__)(); \
    static nrtest::Registrar NR_CAT(test_reg_, __LINE__)(name, NR_CAT(test_fn_, __LINE__)); \
    static void NR_CAT(test_fn_, __LINE__)()

#define CHECK(cond) do { if (!(cond)) nrtest::fail(__FILE__, __LINE__, #cond); } while (0)
#define CHECK_MSG(cond, msg) do { if (!(cond)) nrtest::fail(__FILE__, __LINE__, std::string(#cond) + " — " + (msg)); } while (0)
#define CHECK_NEAR(a, b, tol) do { const double _a = (a), _b = (b); \
    if (!(std::fabs(_a - _b) <= (tol))) nrtest::fail(__FILE__, __LINE__, \
        std::string(#a " ≈ " #b ": ") + std::to_string(_a) + " vs " + std::to_string(_b) + " (tol " + std::to_string(tol) + ")"); } while (0)
#define REQUIRE(cond) do { if (!(cond)) { nrtest::fail(__FILE__, __LINE__, #cond); return; } } while (0)
