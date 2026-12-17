#include "nightrig/core/Parameters.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace nightrig {

ParamSpec ParamSpec::floating(std::string id, int num, std::string name, float mn, float mx, float df,
                              std::string unit, bool log) {
    ParamSpec s;
    s.id = std::move(id); s.numericId = num; s.name = std::move(name);
    s.kind = ParamKind::Float; s.min = mn; s.max = mx; s.def = df; s.unit = std::move(unit); s.logScale = log;
    return s;
}

ParamSpec ParamSpec::boolean(std::string id, int num, std::string name, bool df) {
    ParamSpec s;
    s.id = std::move(id); s.numericId = num; s.name = std::move(name);
    s.kind = ParamKind::Bool; s.min = 0; s.max = 1; s.def = df ? 1.0f : 0.0f;
    s.choices = { "Off", "On" };
    return s;
}

ParamSpec ParamSpec::choice(std::string id, int num, std::string name, std::vector<std::string> choices, int df) {
    ParamSpec s;
    s.id = std::move(id); s.numericId = num; s.name = std::move(name);
    s.kind = ParamKind::Choice; s.min = 0; s.max = static_cast<float>(choices.size() - 1);
    s.def = static_cast<float>(df); s.choices = std::move(choices);
    return s;
}

float ParamSpec::clamp(float v) const noexcept {
    if (!std::isfinite(v)) return def;
    v = std::clamp(v, min, max);
    if (kind != ParamKind::Float) v = std::round(v);
    return v;
}

float ParamSpec::toNormalised(float v) const noexcept {
    v = clamp(v);
    if (max <= min) return 0.0f;
    if (logScale && min > 0.0f) return std::log(v / min) / std::log(max / min);
    return (v - min) / (max - min);
}

float ParamSpec::fromNormalised(float n) const noexcept {
    n = std::clamp(n, 0.0f, 1.0f);
    float v = (logScale && min > 0.0f) ? min * std::pow(max / min, n) : min + n * (max - min);
    return clamp(v);
}

std::string ParamSpec::toText(float v) const {
    v = clamp(v);
    if (kind != ParamKind::Float) {
        const auto i = static_cast<size_t>(v);
        return i < choices.size() ? choices[i] : std::to_string(i);
    }
    std::ostringstream os;
    os.imbue(std::locale::classic());
    if (unit == "Hz" && v >= 1000.0f) os << std::fixed << std::setprecision(2) << v / 1000.0f << " kHz";
    else os << std::fixed << std::setprecision(std::fabs(v) < 10.0f ? 2 : 1) << v << (unit.empty() ? "" : " ") << unit;
    return os.str();
}

ParameterStore::ParameterStore(std::vector<ParamSpec> specs)
    : specs_(std::move(specs)), values_(new std::atomic<float>[specs_.size()]) {
    for (size_t i = 0; i < specs_.size(); ++i) {
        const auto& s = specs_[i];
        if (!byId_.emplace(s.id, static_cast<int>(i)).second)
            throw std::logic_error("duplicate parameter id: " + s.id);
        if (!byNumeric_.emplace(s.numericId, static_cast<int>(i)).second)
            throw std::logic_error("duplicate numeric parameter id: " + std::to_string(s.numericId));
        values_[i].store(s.def);
    }
}

void ParameterStore::set(int index, float v) noexcept {
    const float c = specs_[static_cast<size_t>(index)].clamp(v);
    if (values_[static_cast<size_t>(index)].exchange(c, std::memory_order_relaxed) != c)
        counter_.fetch_add(1, std::memory_order_release);
}

int ParameterStore::indexOf(const std::string& id) const {
    const auto it = byId_.find(id);
    return it == byId_.end() ? -1 : it->second;
}

int ParameterStore::indexOfNumeric(int numericId) const {
    const auto it = byNumeric_.find(numericId);
    return it == byNumeric_.end() ? -1 : it->second;
}

void ParameterStore::resetToDefaults() noexcept {
    for (int i = 0; i < size(); ++i) set(i, specs_[static_cast<size_t>(i)].def);
}

} // namespace nightrig
