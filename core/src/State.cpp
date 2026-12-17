#include "nightrig/core/State.h"
#include <algorithm>
#include <iomanip>
#include <locale>
#include <sstream>

namespace nightrig::state {

static const char* kMagic = "NIGHTRIG-STATE";

static std::string formatFloat(float v) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(9) << v;
    return os.str();
}

static bool parseFloat(const std::string& s, float& out) {
    std::istringstream is(s);
    is.imbue(std::locale::classic());
    float v = 0.0f;
    is >> v;
    if (is.fail()) return false;
    out = v;
    return true;
}

static std::string escape(const std::string& s) {
    std::string r;
    for (char c : s) {
        if (c == '\n') r += "\\n";
        else if (c == '\\') r += "\\\\";
        else r += c;
    }
    return r;
}

static std::string unescape(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) { r += (s[i + 1] == 'n') ? '\n' : s[i + 1]; ++i; }
        else r += s[i];
    }
    return r;
}

std::string serialise(const ParameterStore& params, const std::string& moduleId, int version, const StateMap& meta) {
    std::ostringstream os;
    os << kMagic << '\n' << "module=" << moduleId << '\n' << "version=" << version << '\n';
    for (const auto& [k, v] : meta) os << "meta." << k << '=' << escape(v) << '\n';
    for (int i = 0; i < params.size(); ++i) os << params.spec(i).id << '=' << formatFloat(params.get(i)) << '\n';
    return os.str();
}

bool parse(const std::string& text, StateMap& out, std::string& error) {
    std::istringstream is(text);
    std::string line;
    if (!std::getline(is, line)) { error = "empty state"; return false; }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != kMagic) { error = "not a Nightrig state (bad header)"; return false; }
    while (std::getline(is, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        out[line.substr(0, eq)] = unescape(line.substr(eq + 1));
    }
    return true;
}

LoadResult deserialise(const std::string& text, ParameterStore& params, const std::string& moduleId,
                       int currentVersion, const std::vector<Migration>& migrations) {
    LoadResult r;
    StateMap m;
    if (!parse(text, m, r.error)) return r;
    if (m["module"] != moduleId) { r.error = "state belongs to module '" + m["module"] + "'"; return r; }
    float vf = 0.0f;
    if (!parseFloat(m["version"], vf) || vf < 1.0f) { r.error = "missing/invalid version"; return r; }
    int version = static_cast<int>(vf);
    r.loadedVersion = version;
    if (version > currentVersion) { r.error = "state is from a newer version (" + std::to_string(version) + ")"; return r; }

    auto sorted = migrations;
    std::sort(sorted.begin(), sorted.end(), [](const Migration& a, const Migration& b) { return a.toVersion < b.toVersion; });
    for (const auto& mig : sorted)
        if (mig.toVersion > version && mig.toVersion <= currentVersion) { mig.apply(m); version = mig.toVersion; }

    for (int i = 0; i < params.size(); ++i) {
        const auto it = m.find(params.spec(i).id);
        float v = params.spec(i).def;
        if (it != m.end()) parseFloat(it->second, v);
        params.set(i, v);
    }
    for (const auto& [k, v] : m)
        if (k.rfind("meta.", 0) == 0) r.meta[k.substr(5)] = v;
    r.ok = true;
    return r;
}

std::vector<std::string> diff(const StateMap& a, const StateMap& b) {
    std::vector<std::string> keys;
    for (const auto& [k, v] : a) { auto it = b.find(k); if (it == b.end() || it->second != v) keys.push_back(k); }
    for (const auto& [k, v] : b) if (a.find(k) == a.end()) keys.push_back(k);
    return keys;
}

} // namespace nightrig::state
