#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nightrig {

enum class ParamKind : int { Float = 0, Bool, Choice };

/** Static description of one parameter.
    `id` (string) and `numericId` are STABLE FOREVER (CLAUDE.md §6): never
    rename, reuse or renumber. tests/test_param_ids.cpp guards this. */
struct ParamSpec {
    std::string id;
    int numericId = 0;
    std::string name;
    ParamKind kind = ParamKind::Float;
    float min = 0.0f, max = 1.0f, def = 0.0f;
    std::string unit;
    bool logScale = false;                 // display/normalisation in log domain
    std::vector<std::string> choices;      // for Choice
    bool automatable = true;

    static ParamSpec floating(std::string id, int num, std::string name, float mn, float mx, float df,
                              std::string unit = {}, bool log = false);
    static ParamSpec boolean(std::string id, int num, std::string name, bool df);
    static ParamSpec choice(std::string id, int num, std::string name, std::vector<std::string> choices, int df);

    float clamp(float v) const noexcept;
    float toNormalised(float v) const noexcept;
    float fromNormalised(float n) const noexcept;
    std::string toText(float v) const;
};

/** Lock-free parameter values. set()/get() are real-time safe; lookup by id is not. */
class ParameterStore {
public:
    explicit ParameterStore(std::vector<ParamSpec> specs);

    int size() const noexcept { return static_cast<int>(specs_.size()); }
    const ParamSpec& spec(int index) const noexcept { return specs_[static_cast<size_t>(index)]; }
    const std::vector<ParamSpec>& specs() const noexcept { return specs_; }

    float get(int index) const noexcept { return values_[static_cast<size_t>(index)].load(std::memory_order_relaxed); }
    void set(int index, float v) noexcept;
    int getInt(int index) const noexcept { return static_cast<int>(get(index) + 0.5f); }
    bool getBool(int index) const noexcept { return get(index) >= 0.5f; }

    int indexOf(const std::string& id) const; // -1 if unknown (non-RT)
    int indexOfNumeric(int numericId) const;  // -1 if unknown (non-RT)
    void resetToDefaults() noexcept;

    /** Incremented on every change; lets non-RT workers detect edits cheaply. */
    uint32_t changeCounter() const noexcept { return counter_.load(std::memory_order_acquire); }

private:
    std::vector<ParamSpec> specs_;
    std::unique_ptr<std::atomic<float>[]> values_;
    std::unordered_map<std::string, int> byId_;
    std::unordered_map<int, int> byNumeric_;
    std::atomic<uint32_t> counter_{0};
};

} // namespace nightrig
